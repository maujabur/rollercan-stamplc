#include "can_transport.h"

#include <Arduino.h>
#include <driver/twai.h>

using namespace rcl;

uint32_t TwaiBus::nowMs() const { return millis(); }
uint32_t TwaiBus::nowUs() const { return micros(); }

static bool timingFor(uint32_t bps, twai_timing_config_t& t) {
  switch (bps) {
    case 1000000: t = TWAI_TIMING_CONFIG_1MBITS(); return true;
    case 500000: t = TWAI_TIMING_CONFIG_500KBITS(); return true;
    case 125000: t = TWAI_TIMING_CONFIG_125KBITS(); return true;
    default: return false;  // o RollerCAN só oferece estes três
  }
}

// Formato: "T> 110000A8 x 8 | 60 70 00 00 00 00 00 00" (x = estendido, s = padrão, r = RTR).
void TwaiBus::traceFrame(char dir, char tag, uint32_t id, bool extd, bool rtr, uint8_t dlc, const uint8_t* data) {
  if (!trace_ || !traceOut_) return;
  char buf[96];
  int n = snprintf(buf, sizeof buf, "%c%c%c %08lX %c%s %u |", dir, dir == 'T' ? '>' : '<', tag, (unsigned long)id,
                   extd ? 'x' : 's', rtr ? "r" : "", dlc);
  for (uint8_t i = 0; i < dlc && i < 8 && n < (int)sizeof buf - 4; ++i) n += snprintf(buf + n, sizeof buf - n, " %02X", data[i]);
  traceOut_(buf);
}

bool TwaiBus::install(uint32_t bps) {
  twai_timing_config_t timing;
  if (!timingFor(bps, timing)) return false;
  twai_general_config_t g = TWAI_GENERAL_CONFIG_DEFAULT(static_cast<gpio_num_t>(tx_), static_cast<gpio_num_t>(rx_),
                                                        TWAI_MODE_NORMAL);
  g.tx_queue_len = 8;
  g.rx_queue_len = 32;
  twai_filter_config_t filter = TWAI_FILTER_CONFIG_ACCEPT_ALL();
  if (twai_driver_install(&g, &timing, &filter) != ESP_OK) return false;  // sem abort (ao contrário de ESP_ERROR_CHECK)
  if (twai_start() != ESP_OK) {
    twai_driver_uninstall();
    return false;
  }
  installed_ = true;
  bps_ = bps;
  return true;
}

void TwaiBus::uninstall() {
  if (!installed_) return;
  twai_stop();
  twai_driver_uninstall();
  installed_ = false;
}

bool TwaiBus::begin(int txPin, int rxPin, uint32_t bps) {
  tx_ = txPin;
  rx_ = rxPin;
  return install(bps);
}

bool TwaiBus::setBitrate(uint32_t bps) {
  twai_timing_config_t probe;
  if (!timingFor(bps, probe)) return false;
  uint32_t old = bps_;
  uninstall();
  if (install(bps)) return true;
  if (old) install(old);  // volta ao anterior em caso de falha
  return false;
}

// Cancela transmissões pendentes: stop descarta a fila de TX e interrompe o quadro em curso.
// Evita que um comando "atrasado" seja entregue depois de o operador ter sido avisado da falha.
void TwaiBus::abortPending() {
  twai_status_info_t si;
  if (twai_get_status_info(&si) != ESP_OK) return;
  if (si.state == TWAI_STATE_RUNNING) {
    twai_stop();
    twai_start();
    ++restarts_;
  }
}

BusErr TwaiBus::transact(const proto::Frame& req, const proto::Match& m, proto::Frame& reply, uint32_t timeoutMs) {
  if (!installed_) return BusErr::Down;
  twai_status_info_t si;
  if (twai_get_status_info(&si) != ESP_OK) return BusErr::Down;
  if (si.state == TWAI_STATE_BUS_OFF) {
    twai_initiate_recovery();  // assíncrono; chamadas seguintes falham até concluir
    return BusErr::Down;
  }
  if (si.state == TWAI_STATE_RECOVERING) return BusErr::Down;
  if (si.state == TWAI_STATE_STOPPED && twai_start() != ESP_OK) return BusErr::Down;

  twai_message_t rx;
  while (twai_receive(&rx, 0) == ESP_OK) {  // descarta respostas antigas
    traceFrame('R', '~', rx.identifier, rx.extd, rx.rtr, rx.data_length_code, rx.data);
  }

  twai_message_t tx = {};
  tx.extd = 1;
  tx.identifier = req.id;
  tx.data_length_code = req.len;
  memcpy(tx.data, req.data, req.len);
  if (twai_transmit(&tx, pdMS_TO_TICKS(10)) != ESP_OK) {
    ++txFail_;
    abortPending();
    return BusErr::TxFail;
  }
  ++framesTx_;
  traceFrame('T', ' ', tx.identifier, true, false, tx.data_length_code, tx.data);

  const uint32_t start = millis();
  for (;;) {
    uint32_t elapsed = millis() - start;
    if (elapsed >= timeoutMs) break;
    if (twai_receive(&rx, pdMS_TO_TICKS(timeoutMs - elapsed)) != ESP_OK) break;
    proto::Frame f;
    f.id = rx.identifier;
    f.len = rx.data_length_code;
    memset(f.data, 0, 8);
    memcpy(f.data, rx.data, rx.data_length_code <= 8 ? rx.data_length_code : 8);
    const bool ok = rx.extd && !rx.rtr && rx.data_length_code == 8 && proto::matches(m, f);
    traceFrame('R', ok ? '+' : '-', rx.identifier, rx.extd, rx.rtr, rx.data_length_code, rx.data);
    if (ok) {
      ++framesRx_;
      reply = f;
      return BusErr::Ok;
    }
  }
  ++timeouts_;
  abortPending();
  return BusErr::Timeout;
}

void TwaiBus::diag(BusDiag& o) {
  memset(&o, 0, sizeof o);
  o.bitrate = bps_;
  o.framesTx = framesTx_;
  o.framesRx = framesRx_;
  o.timeouts = timeouts_;
  o.restarts = restarts_;
  o.txFailed = txFail_;
  twai_status_info_t si;
  if (!installed_ || twai_get_status_info(&si) != ESP_OK) {
    o.state = "NOT_INSTALLED";
    return;
  }
  switch (si.state) {
    case TWAI_STATE_STOPPED: o.state = "STOPPED"; break;
    case TWAI_STATE_RUNNING: o.state = "RUNNING"; break;
    case TWAI_STATE_BUS_OFF: o.state = "BUS_OFF"; break;
    case TWAI_STATE_RECOVERING: o.state = "RECOVERING"; break;
  }
  o.txErrCounter = si.tx_error_counter;
  o.rxErrCounter = si.rx_error_counter;
  o.txFailed += si.tx_failed_count;
  o.rxMissed = si.rx_missed_count;
  o.rxOverrun = si.rx_overrun_count;
  o.arbLost = si.arb_lost_count;
  o.busErrors = si.bus_error_count;
  o.msgsToTx = si.msgs_to_tx;
  o.msgsToRx = si.msgs_to_rx;
}
