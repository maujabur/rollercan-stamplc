#include "ui_task.h"

#include <Arduino.h>
#include <M5Unified.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <string.h>

#include "board.h"
#include "cli_parser.h"
#include "service.h"
#include "ui_input.h"
#include "ui_model.h"
#include "ui_text.h"

using namespace rcl;
using namespace rcl::ui;

namespace uitask {

namespace {

constexpr uint32_t kButtonMs = 10;   // amostragem dos botões
constexpr uint32_t kRenderMs = 100;  // no máximo 10 quadros/s; só desenha se a View mudou
constexpr uint32_t kSupplyMs = 1000; // INA226

// Layout 240x135 (paisagem). Alturas em pixels.
constexpr int kW = 240, kH = 135;
constexpr int kHeaderH = 16, kRowH = 15, kAlertY = kHeaderH + 6 * kRowH, kAlertH = 14, kFooterY = kAlertY + kAlertH;

M5Canvas* gCanvas = nullptr;
volatile bool gCapture = false;
int gW = 0, gH = 0, gRot = 0;
char gFw[12] = "?";

constexpr uint16_t kEditBg = 0x2945;  // cinza-azulado escuro: fundo da linha em edição

uint16_t color(Style s) {
  switch (s) {
    case Style::Dim: return TFT_DARKGREY;
    case Style::Value: return TFT_CYAN;
    case Style::Warn: return TFT_YELLOW;
    case Style::Danger: return TFT_RED;
    case Style::Edit: return TFT_YELLOW;
    case Style::Cursor: return TFT_BLACK;
    case Style::Disabled: return 0x4208;  // cinza escuro
    default: return TFT_WHITE;
  }
}

// Destaque de números (só apresentação): rótulos e unidades em cor discreta, valores em destaque.
// Linhas desatualizadas, desabilitadas, de cursor ou de edição continuam numa cor só.
constexpr uint16_t kLabel = 0xB596;  // cinza claro
uint16_t labelColor(Style s) {
  switch (s) {
    case Style::Normal:
    case Style::Value:
    case Style::Edit: return kLabel;
    default: return 0;  // sem distinção
  }
}
uint16_t numberColor(Style s) {
  switch (s) {
    case Style::Normal: return TFT_WHITE;
    case Style::Value: return TFT_CYAN;
    case Style::Warn:
    case Style::Danger: return TFT_WHITE;
    case Style::Edit: return TFT_YELLOW;
    default: return 0;
  }
}

// Desenha a linha em trechos, com os números na cor de destaque.
void drawRich(M5Canvas& c, const char* text, int x, int y, Style st, uint16_t bg) {
  const uint16_t base = color(st);
  const uint16_t lab = labelColor(st) ? labelColor(st) : base;
  const uint16_t num = numberColor(st) ? numberColor(st) : base;
  Seg seg[12];
  const int n = splitNumbers(text, seg, 12);
  char part[kText];
  for (int i = 0; i < n; ++i) {
    memcpy(part, text + seg[i].start, seg[i].len);
    part[seg[i].len] = '\0';
    c.setTextColor(seg[i].number ? num : lab, bg);
    c.drawString(part, x, y);
    x += c.textWidth(part);
  }
}

uint16_t background(Style s) {
  if (s == Style::Edit) return kEditBg;  // 0.3.2: preto sobre amarelo era pouco legível no display
  if (s == Style::Cursor) return TFT_WHITE;
  return TFT_BLACK;
}

void draw(const View& v) {
  M5Canvas& c = *gCanvas;
  c.fillScreen(TFT_BLACK);
  c.setTextDatum(textdatum_t::middle_left);

  // Cabeçalho: tela | enlace | estado da saída (sempre visível, inclusive em edição)
  c.setFont(&fonts::Font2);
  c.setTextColor(TFT_WHITE, TFT_BLACK);
  c.drawString(v.title, 2, kHeaderH / 2);
  c.setTextColor(v.linkOk ? TFT_GREEN : TFT_RED, TFT_BLACK);
  c.drawString(v.link, 92, kHeaderH / 2);
  uint16_t obg, ofg;
  const char* otext;
  switch (v.out) {
    case OutBadge::On: obg = TFT_RED; ofg = TFT_WHITE; otext = "ENABLED"; break;
    case OutBadge::Off: obg = 0x0320; ofg = TFT_WHITE; otext = "DISABLED"; break;  // verde escuro
    case OutBadge::Unconfirmed: obg = TFT_MAGENTA; ofg = TFT_WHITE; otext = "OFF ???"; break;
    default: obg = TFT_MAGENTA; ofg = TFT_WHITE; otext = "OUT ?"; break;
  }
  c.fillRect(kW - 72, 0, 72, kHeaderH, obg);
  c.setTextColor(ofg, obg);
  c.setTextDatum(textdatum_t::middle_center);
  c.drawString(otext, kW - 36, kHeaderH / 2);
  c.setTextDatum(textdatum_t::middle_left);

  // Moldura indica o estado da interação: navegação (sem), menu (ciano), edição (amarelo), confirmação (vermelho)
  uint16_t frame = TFT_BLACK;
  if (v.mode == Mode::Menu) frame = TFT_CYAN;
  if (v.mode == Mode::Edit || v.mode == Mode::EditMenu) frame = TFT_YELLOW;
  if (v.mode == Mode::Confirm) frame = TFT_RED;
  if (frame != TFT_BLACK) c.drawRect(0, kHeaderH, kW, 6 * kRowH + 1, frame);

  for (int i = 0; i < kLines; ++i) {
    const Line& l = v.lines[i];
    if (!l.text[0]) continue;
    const int y = kHeaderH + i * kRowH;
    const uint16_t bg = background(l.style);
    if (bg != TFT_BLACK) c.fillRect(2, y + 1, kW - 4, kRowH - 1, bg);
    drawRich(c, l.text, 5, y + kRowH / 2 + 1, l.style, bg);
  }

  // Linha de alerta
  if (v.alert[0]) {
    const bool danger = v.alertStyle == Style::Danger;
    const uint16_t bg = danger ? TFT_RED : TFT_BLACK;
    if (danger) c.fillRect(0, kAlertY, kW, kAlertH, bg);
    c.setFont(&fonts::Font0);
    if (danger) {
      c.setTextColor(TFT_WHITE, bg);
      c.drawString(v.alert, 3, kAlertY + kAlertH / 2);
    } else {
      drawRich(c, v.alert, 3, kAlertY + kAlertH / 2, v.alertStyle, bg);
    }
  }

  // Rodapé: funções atuais de A | B | C
  c.setFont(&fonts::Font0);
  c.setTextDatum(textdatum_t::middle_center);
  for (int i = 0; i < 3; ++i) {
    const int x = i * (kW / 3);
    c.drawRect(x, kFooterY, kW / 3, kH - kFooterY, 0x4208);
    c.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
    c.drawString(v.hint[i], x + kW / 6, kFooterY + (kH - kFooterY) / 2);
  }
  c.pushSprite(&M5.Display, 0, 0);
}

// Captura do framebuffer que acabou de ser enviado ao painel (não é fotografia do display).
// Formato: "SCR BEGIN w h RGB888", w x h pixels em linhas "SCR <y> <hex>", "SCR END".
void sendCapture() {
  M5Canvas& c = *gCanvas;
  char head[48];
  snprintf(head, sizeof head, "SCR BEGIN %d %d RGB888\r\n", kW, kH);
  service::printRaw(head, strlen(head));
  static char row[16 + kW * 6 + 4];
  static const char* hx = "0123456789ABCDEF";
  for (int y = 0; y < kH; ++y) {
    int n = snprintf(row, sizeof row, "SCR %d ", y);
    for (int x = 0; x < kW; ++x) {
      RGBColor p = c.readPixelRGB(x, y);
      const uint8_t b3[3] = {p.R8(), p.G8(), p.B8()};
      for (uint8_t b : b3) {
        row[n++] = hx[b >> 4];
        row[n++] = hx[b & 15];
      }
    }
    row[n++] = '\r';
    row[n++] = '\n';
    service::printRaw(row, n);
  }
  service::printRaw("SCR END\r\nOK\r\n", 13);
}

void submit(UiModel& model, const Request& rq, uint32_t now) {
  if (!rq.submit) return;
  ParseResult pr = parseLine(rq.text);
  pr.cmd.origin = 1;
  pr.cmd.expectRev = rq.expectRev;
  model.onSubmitted(service::submit(pr, rq.urgent, rq.text), now);
}

void task(void*) {
  UiModel model;
  model.setFirmware(gFw);
  ButtonTracker buttons;
  View last;
  memset(&last, 0xFF, sizeof last);
  uint32_t nextRender = 0, nextSupply = 0, resultSeq = 0;
  Snapshot snap = service::latest();
  for (;;) {
    const uint32_t now = millis();
    M5.update();  // leitura dos botões no expansor (I2C interno; só esta tarefa usa o barramento)
    const uint8_t raw = (M5.BtnA.isPressed() ? 1 : 0) | (M5.BtnB.isPressed() ? 2 : 0) | (M5.BtnC.isPressed() ? 4 : 0);
    Event ev[6];
    const int n = buttons.update(raw, now, ev, 6);
    if (n) snap = service::latest();
    for (int i = 0; i < n; ++i) submit(model, model.onEvent(ev[i], snap, now), now);

    service::LocalResult lr;
    if (service::takeLocalResult(resultSeq, lr)) {
      resultSeq = lr.seq;
      model.onResult(lr.ok, lr.text, now);
    }

    if (now >= nextSupply) {
      nextSupply = now + kSupplyMs;
      const float mv = M5.Power.getExtVoltage(m5::ext_port_mask_t::ext_PWRCAN);
      board::storeSupplyCentiV(mv > 100.0f, static_cast<int32_t>(mv / 10.0f + 0.5f));
    }

    if (now >= nextRender) {
      nextRender = now + kRenderMs;
      snap = service::latest();
      model.onTick(snap, now);
      View v;
      model.render(snap, now, v);
      if (memcmp(&v, &last, sizeof v) != 0 || gCapture) {
        draw(v);
        last = v;
      }
      if (gCapture) {
        gCapture = false;
        sendCapture();
      }
    }
    vTaskDelay(pdMS_TO_TICKS(kButtonMs));
  }
}

}  // namespace

void begin(const char* fwVersion) {
  snprintf(gFw, sizeof gFw, "%s", fwVersion);
  // Paisagem: o painel é 135x240; se o M5GFX iniciar em retrato, gira 90 graus.
  if (M5.Display.width() < M5.Display.height()) M5.Display.setRotation((M5.Display.getRotation() + 1) & 3);
  gW = M5.Display.width();
  gH = M5.Display.height();
  gRot = M5.Display.getRotation();
  static M5Canvas canvas(&M5.Display);
  canvas.setColorDepth(16);
  canvas.createSprite(kW, kH);  // 64,8 kB: desenho fora da tela, sem cintilação
  gCanvas = &canvas;
  // Núcleo 1, prioridade 1 (abaixo da tarefa de barramento).
  xTaskCreatePinnedToCore(task, "ui", 8192, nullptr, 1, nullptr, 1);
}

void requestCapture() { gCapture = true; }

void geometry(int& w, int& h, int& rotation) {
  w = gW;
  h = gH;
  rotation = gRot;
}

}  // namespace uitask
