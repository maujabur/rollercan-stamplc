#include "service.h"

#include <Arduino.h>
#include <stdio.h>
#include <string.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <freertos/task.h>

namespace service {

namespace {

class SerialSink : public rcl::LineSink {
 public:
  void line(const char* text) override {
    // Uma escrita por linha, seguida de flush(): o HWCDC do Arduino-ESP32 2.0.17 perdia trechos em
    // rajadas de várias escritas pequenas (observado em bancada com HELP). Sem terminal conectado,
    // write/flush retornam sem bloquear (o HWCDC descarta); com terminal, o bloqueio é limitado
    // por Serial.setTxTimeoutMs().
    char buf[224];
    int n = snprintf(buf, sizeof buf - 2, "%s", text);
    if (n < 0) return;
    if (n > static_cast<int>(sizeof buf) - 3) n = sizeof buf - 3;
    buf[n++] = '\r';
    buf[n++] = '\n';
    Serial.write(reinterpret_cast<const uint8_t*>(buf), n);
    Serial.flush();
  }
};

SerialSink gSink;
QueueHandle_t gQueue = nullptr;
rcl::Controller* gCtl = nullptr;
rcl::Snapshot gSnap;
portMUX_TYPE gMux = portMUX_INITIALIZER_UNLOCKED;

void publish() {
  portENTER_CRITICAL(&gMux);
  gSnap = gCtl->snapshot();
  portEXIT_CRITICAL(&gMux);
}

void busTask(void*) {
  gCtl->boot(gSink);
  publish();
  rcl::ParseResult job;
  for (;;) {
    uint32_t wait = gCtl->suggestedPollWaitMs();
    if (xQueueReceive(gQueue, &job, pdMS_TO_TICKS(wait)) == pdTRUE) {
      gCtl->execute(job, gSink);
    }
    gCtl->poll(gSink);
    publish();
  }
}

}  // namespace

void begin(rcl::IBus& bus, const rcl::BuildInfo& info) {
  static rcl::Controller ctl(bus);  // vida útil = programa
  gCtl = &ctl;
  ctl.setBuildInfo(info);
  gQueue = xQueueCreate(8, sizeof(rcl::ParseResult));
  gSnap = ctl.snapshot();
  // Prioridade acima da tarefa loop() (1) para que o DISABLE e o polling não esperem pela serial.
  xTaskCreatePinnedToCore(busTask, "bus", 8192, nullptr, 2, nullptr, 0);
}

bool submit(const rcl::ParseResult& pr, bool urgent) {
  if (!gQueue) return false;
  return (urgent ? xQueueSendToFront(gQueue, &pr, 0) : xQueueSend(gQueue, &pr, 0)) == pdTRUE;
}

rcl::Snapshot latest() {
  rcl::Snapshot s;
  portENTER_CRITICAL(&gMux);
  s = gSnap;
  portEXIT_CRITICAL(&gMux);
  return s;
}

void printLine(const char* text) { gSink.line(text); }

}  // namespace service
