#include "service.h"

#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <freertos/task.h>
#include <stdio.h>
#include <string.h>

#include "console.h"

namespace service {

namespace {

void writeLine(const char* text) { console::writeLine(text); }

class SerialSink : public rcl::LineSink {
 public:
  void line(const char* text) override { writeLine(text); }
};

// Sink de comandos locais: eventos ('!') seguem para a serial; respostas são capturadas para a UI.
class LocalSink : public rcl::LineSink {
 public:
  char last[96] = {0};
  char warn[96] = {0};
  void line(const char* text) override {
    if (text[0] == '!') {
      writeLine(text);
      return;
    }
    if (strncmp(text, "warn=", 5) == 0 && !warn[0]) snprintf(warn, sizeof warn, "%s", text + 5);
    snprintf(last, sizeof last, "%s", text);
  }
};

struct Job {
  rcl::ParseResult pr;
  char text[32];
};

SerialSink gSink;
QueueHandle_t gQueue = nullptr;
rcl::Controller* gCtl = nullptr;
rcl::Snapshot gSnap;
LocalResult gLocal{};
portMUX_TYPE gMux = portMUX_INITIALIZER_UNLOCKED;

void publish() {
  portENTER_CRITICAL(&gMux);
  gSnap = gCtl->snapshot();
  portEXIT_CRITICAL(&gMux);
}

void runLocal(const Job& job) {
  LocalSink sink;
  gCtl->execute(job.pr, sink);
  const bool ok = strncmp(sink.last, "OK", 2) == 0;
  LocalResult r;
  r.ok = ok;
  if (ok) snprintf(r.text, sizeof r.text, "%s: OK", job.text);
  else snprintf(r.text, sizeof r.text, "%s", sink.last[0] ? sink.last : "no reply");
  char ev[160];
  snprintf(ev, sizeof ev, "! LOCAL %s -> %s", job.text, sink.last[0] ? sink.last : "?");
  writeLine(ev);
  portENTER_CRITICAL(&gMux);
  r.seq = gLocal.seq + 1;
  gLocal = r;
  portEXIT_CRITICAL(&gMux);
}

void busTask(void*) {
  gCtl->boot(gSink);
  publish();
  Job job;
  for (;;) {
    uint32_t wait = gCtl->suggestedPollWaitMs();
    if (xQueueReceive(gQueue, &job, pdMS_TO_TICKS(wait)) == pdTRUE) {
      if (job.pr.cmd.origin == 1) runLocal(job);
      else gCtl->execute(job.pr, gSink);
      publish();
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
  gQueue = xQueueCreate(8, sizeof(Job));
  gSnap = ctl.snapshot();
  // Núcleo 0, prioridade acima de loop() e da UI (1): DISABLE e polling não esperam serial nem display.
  xTaskCreatePinnedToCore(busTask, "bus", 8192, nullptr, 2, nullptr, 0);
}

bool submit(const rcl::ParseResult& pr, bool urgent, const char* text) {
  if (!gQueue) return false;
  Job job;
  job.pr = pr;
  snprintf(job.text, sizeof job.text, "%s", text ? text : "");
  return (urgent ? xQueueSendToFront(gQueue, &job, 0) : xQueueSend(gQueue, &job, 0)) == pdTRUE;
}

rcl::Snapshot latest() {
  rcl::Snapshot s;
  portENTER_CRITICAL(&gMux);
  s = gSnap;
  portEXIT_CRITICAL(&gMux);
  return s;
}

bool takeLocalResult(uint32_t lastSeq, LocalResult& out) {
  portENTER_CRITICAL(&gMux);
  out = gLocal;
  portEXIT_CRITICAL(&gMux);
  return out.seq != lastSeq;
}

void printLine(const char* text) { writeLine(text); }

void printRaw(const char* text, size_t len) { console::writeRaw(text, len); }

}  // namespace service
