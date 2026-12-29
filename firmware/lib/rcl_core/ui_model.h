// Modelo da interface local (display 240x135 + 3 botões). Puro e testável no host.
//
// - Entrada: eventos de botão (ui_input.h) e o Snapshot publicado pela tarefa de barramento.
// - Saída: texto de comando da CLI (passa pelo mesmo parser e pelo mesmo Controller) e uma View
//   (texto pronto para desenhar). Nenhum acesso a CAN; nenhum valor enviado sem confirmação explícita.
// - Conflitos: uma edição guarda a revisão (Snapshot::rev) do momento em que começou. A confirmação é
//   enviada com expectRev; o Controller rejeita (ERR CONFLICT) se o estado de controle mudou nesse meio
//   tempo, inclusive por um comando da serial. Ver docs/interface-local.md.
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#include "controller.h"
#include "ui_input.h"

namespace rcl {
namespace ui {

enum class Screen : uint8_t { Status, Speed, Position, Current, Encoder, Limits, Diag, Count };
enum class Mode : uint8_t { Nav, Menu, Edit, EditMenu, Confirm };
enum class Style : uint8_t { Normal, Dim, Value, Warn, Danger, Edit, Cursor, Disabled };

constexpr uint32_t kStaleMs = 1000;       // telemetria mais velha que isto é exibida como desatualizada
constexpr uint32_t kMessageMs = 4000;     // duração de mensagens de resultado
constexpr int kLines = 6;
constexpr int kText = 40;

struct Line {
  char text[kText];
  Style style;
};

enum class OutBadge : uint8_t { Off, On, Unknown, Unconfirmed };

struct View {
  char title[12];
  char link[16];
  bool linkOk;
  OutBadge out;
  Mode mode;
  Line lines[kLines];
  char alert[kText];
  Style alertStyle;
  char hint[3][14];
};

struct Request {
  bool submit = false;
  bool urgent = false;      // DISABLE: frente da fila
  uint32_t expectRev = 0;   // 0 = sem verificação de conflito
  char text[32] = {0};      // linha de comando (mesma sintaxe da CLI)
};

const char* screenName(Screen s);

class UiModel {
 public:
  UiModel();

  // Evento de botão. Pode gerar um pedido de comando.
  Request onEvent(const Event& ev, const Snapshot& s, uint32_t now);
  // Chamar a cada ciclo: cancela edição em perda de enlace e marca edição desatualizada.
  void onTick(const Snapshot& s, uint32_t now);
  // Resultado de um comando local (OK ou "ERR ...").
  void onResult(bool ok, const char* text, uint32_t now);
  // Informa que o pedido foi enfileirado (true) ou rejeitado por fila cheia (false).
  void onSubmitted(bool queued, uint32_t now);

  void render(const Snapshot& s, uint32_t now, View& v) const;
  void setFirmware(const char* version) { snprintf(fw_, sizeof fw_, "%s", version); }

  Screen screen() const { return screen_; }
  Mode mode() const { return mode_; }
  int32_t editValue() const { return editValue_; }
  bool editStale() const { return editStale_; }
  bool pending() const { return pending_; }

 // O que está sendo editado (Missão 002A: além dos setpoints, posição relativa e limites).
  enum class Target : uint8_t { Speed, PosAbs, PosRel, Current, LimCurrent, LimMinAbs, LimMaxAbs, LimMinRel, LimMaxRel, CenterHalf };
  Target target() const { return target_; }
  bool coordRel() const { return coordRel_; }

 private:
  struct Action;
  int actions(const Snapshot& s, const Action** out) const;
  bool actionEnabled(const Action& a, const Snapshot& s, const char** why) const;
  void actionLabel(const Action& a, const Snapshot& s, char* buf, size_t n) const;
  Request activate(const Action& a, const Snapshot& s, uint32_t now);
  void startEdit(Target t, const Snapshot& s);
  void stepEdit(int dir, uint8_t level, const Snapshot& s);
  void clampEdit(const Snapshot& s);
  bool buildEditCommand(const Snapshot& s, char* buf, size_t n) const;
  Request apply(const Snapshot& s, uint32_t now);
  void message(const char* text, Style st, uint32_t now);
  void toNav();
  void openConfirm(int kind, const Snapshot& s);
  int32_t stepValue() const;
  int32_t nextStep() const;
  int stepCount() const;
  const int32_t* steps() const;
  bool relActive(const Snapshot& s) const;

  Screen screen_ = Screen::Status;
  Mode mode_ = Mode::Nav;
  int cursor_ = 0;
  Target target_ = Target::Speed;
  int32_t editValue_ = 0;
  uint32_t editRev_ = 0;
  bool editStale_ = false;
  int stepIdx_ = 1;
  bool coordRel_ = true;  // preferência: editar posição/limites em REL quando houver zero válido
  // Confirmação: 1 ENABLE, 2 MODE, 3 limite/edição com confirmação, 4 ZERO, 5 ZERO CLEAR
  int confirmKind_ = 0;
  bool confirmYes_ = false;
  uint32_t confirmRev_ = 0;
  char confirmCmd_[32] = {0};
  bool pending_ = false;
  char msg_[kText] = {0};
  Style msgStyle_ = Style::Normal;
  uint32_t msgUntil_ = 0;
  char fw_[12] = "?";
};

}  // namespace ui
}  // namespace rcl
