#include "help.h"

#include <string.h>

#include "controller.h"

namespace rcl {

namespace {

// Texto da CLI em inglês/ASCII (mnemônicos e parsing por scripts). A documentação do projeto é em português.
const char* const kOverview[] = {
    "RollerCAN bench CLI. One command per line (LF or CR). Case-insensitive.",
    "Every command ends with 'OK' or 'ERR <CODE> <message>'. Lines starting '!' are asynchronous",
    "events, 'M' are MONITOR samples, '#' are comments. Output starts DISABLED at boot.",
    "",
    "READ-ONLY",
    "  HELP [CMD|UNITS|SAFETY|EXAMPLES]   this text            alias: H ?",
    "  INFO                               firmware, limits, motor identity/version   alias: I",
    "  STATUS                             full state, targets, telemetry             alias: ST",
    "  PING                               discovery probe, prints round trip",
    "  PID [SPEED|POSITION]               read PID gains",
    "  ERRORS                             fault bits and protections",
    "  CAN                                CAN controller diagnostics and counters",
    "  MONITOR [<ms>|OFF]                 periodic telemetry, 50..10000 ms, default 250   alias: MON",
    "",
    "MODE (output must be OFF; setpoints are reset to neutral)",
    "  MODE [SPEED|POSITION|CURRENT|ENCODER]   no argument = read mode              alias: M",
    "",
    "SETPOINTS (only while ENABLED and in the matching mode; no argument = read)",
    "  SPEED [<rpm>]       signed, 2 decimals, |x| <= speed limit                    alias: SP",
    "  POSITION [<deg>]    ABSOLUTE degrees, within position window                 alias: POS",
    "  RPOS [<deg>]        RELATIVE to ZERO (host-only reference); ERR NO_ZERO if none  alias: RP",
    "  CURRENT [<mA>]      signed, |x| <= current limit                              alias: CUR",
    "  ENCODER [SET <n>]   counter read / write (SET needs output OFF)               alias: ENC",
    "",
    "OUTPUT",
    "  ENABLE              neutral setpoint applied first; never moves by itself      alias: EN",
    "  DISABLE             always allowed, highest priority                           alias: DIS",
    "",
    "HOST SETTINGS (never written to the motor's flash)",
    "  LIMIT [CURRENT <mA>|SPEED <rpm>|POSITION <min> <max>]   needs output OFF",
    "  LIMIT RPOS <min> <max> | LIMIT CENTER <half>  relative window, stored as absolute",
    "  ZERO [CLEAR|STATUS]  host-only position reference (output OFF); lost on boot/link loss",
    "  WATCHDOG [<ms>|OFF]  auto-DISABLE after operator silence (default OFF)",
    "  TARGET [<id>]        motor CAN ID the host talks to (default 0xA8)",
    "  BITRATE [<bps>|SCAN] host CAN bitrate: 1000000, 500000, 125000",
    "  CLEAR                release stall lock (does not re-enable)                    alias: CLR",
    "  TRACE [ON|OFF]       print every CAN frame sent/received (diagnostics)         alias: TR",
    "  SCREEN               dump the local display framebuffer as 'SCR' lines, then OK",
    "  READ <0x70xx>        read one motor parameter (diagnostic, read-only)",
    "LOCAL UI: buttons A/B/C on the StamPLC; hold B (0.8 s) = DISABLE from any screen.",
    "  Local commands are logged here as '! LOCAL <cmd> -> <result>'.",
    "",
    "More: HELP UNITS | HELP SAFETY | HELP EXAMPLES | HELP CMD",
    nullptr,
};

const char* const kUnits[] = {
    "UNITS (physical units on the CLI, converted internally to protocol x100 integers)",
    "  speed     RPM, signed, resolution 0.01      example: SPEED 12.5   SPEED -0.05",
    "  position  degrees, signed, res. 0.01        example: POSITION 90   POSITION -720.25",
    "  current   mA, signed, res. 0.01             example: CURRENT 150",
    "  voltage   V (read-only)   temperature  degrees C (read-only, MCU)",
    "  encoder   detent index of the internal haptic mode (integer; ~43.8 per rev, bench-confirmed)",
    "More than 2 decimals is an error (no silent rounding). Numbers: [+-]digits[.dd]",
    "Defaults: speed limit 300 rpm (SPEED mode only), current limit 300 mA, position window -3600..3600 deg",
    "Ceilings (rebuild to change): 1500 rpm, 500 mA, position window WIDTH <= 72000 deg",
    "  (absolute position may be any value the protocol represents: +-21000000 deg)",
    nullptr,
};

const char* const kSafety[] = {
    "SAFETY",
    "  - Output is DISABLED at boot; nothing moves until ENABLE.",
    "  - ENABLE first writes neutral setpoints (speed 0, current 0, position = actual), then enables.",
    "  - Setpoints are rejected while disabled, or in the wrong mode.",
    "  - POSITION mode: the motor has no speed limit; speed is bounded only by the current limit.",
    "  - MODE only works with output OFF and resets setpoints to neutral.",
    "  - DISABLE cannot be confirmed if the CAN bus is down: the motor may stay enabled.",
    "    Remove power (6-16 V supply) or use the device button in that case.",
    "  - Link loss (3 missed polls) raises '! LINK_LOST'; on recovery the output is forced OFF.",
    "  - Host never saves to flash, changes motor CAN ID/bitrate, calibration or protections.",
    "  - Supply must stay within 6..16 V: the StamPLC PWR-CAN port follows its input voltage.",
    nullptr,
};

const char* const kExamples[] = {
    "EXAMPLES (first bench test, no load, supervised)",
    "  PING                 -> ping target=0xA8 ok rtt_us=...",
    "  INFO                 -> motor identity and firmware version",
    "  STATUS               -> output=OFF expected",
    "  MODE SPEED           -> mode=SPEED output=OFF setpoints=neutral",
    "  ENABLE               -> output=ON (shaft still)",
    "  SPEED 30             -> 30 rpm",
    "  SPEED 0.5            -> very slow motion",
    "  SPEED 0",
    "  DISABLE              -> output=OFF",
    "  MONITOR 200          -> M lines, MONITOR OFF to stop",
    nullptr,
};

const char* const kCmd[] = {
    "ERROR CODES: UNKNOWN_CMD MISSING_ARG BAD_ARG TOO_MANY_ARGS TOO_LONG RANGE STATE LINK FAULT MISMATCH",
    "             CONFLICT NO_ZERO INTERNAL",
    "EVENTS: LINK_UP LINK_LOST LINK_RESTORED OUTPUT_OFF_BY_DEVICE UNEXPECTED_OUTPUT_ON OUTPUT_FORCED_OFF",
    "        MODE_CHANGED_ON_DEVICE FAULT WATCHDOG VIN_OUT_OF_RANGE BOOT LOCAL ZERO_INVALIDATED",
    "MONITOR: M <t_ms> <mode> <output> <speed_rpm> <position_deg> <current_mA> <vin_V> <temp_C> <fault_bits>",
    "Not provided on purpose: save to flash, change motor CAN ID or bitrate, calibration, protection toggles.",
    nullptr,
};

void emit(LineSink& out, const char* const* lines) {
  for (; *lines; ++lines) out.line(*lines);
}

}  // namespace

bool printHelp(LineSink& out, const char* topic) {
  if (!topic || !*topic) {
    emit(out, kOverview);
  } else if (strcmp(topic, "UNITS") == 0) {
    emit(out, kUnits);
  } else if (strcmp(topic, "SAFETY") == 0) {
    emit(out, kSafety);
  } else if (strcmp(topic, "EXAMPLES") == 0) {
    emit(out, kExamples);
  } else if (strcmp(topic, "CMD") == 0) {
    emit(out, kCmd);
  } else {
    return false;
  }
  return true;
}

}  // namespace rcl
