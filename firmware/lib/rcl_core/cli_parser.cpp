#include "cli_parser.h"

#include <stdio.h>
#include <string.h>

#include "units.h"

namespace rcl {

namespace {

constexpr int kMaxTokens = 6;

struct Tokens {
  char buf[kMaxLine + 1];
  const char* tok[kMaxTokens];
  int n = 0;
};

char upper(char c) { return (c >= 'a' && c <= 'z') ? static_cast<char>(c - 32) : c; }

// Retorna false se houver tokens demais.
bool tokenize(const char* line, Tokens& t) {
  size_t len = strlen(line);
  memcpy(t.buf, line, len + 1);
  char* p = t.buf;
  t.n = 0;
  while (*p) {
    while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') *p++ = '\0';
    if (!*p) break;
    if (t.n >= kMaxTokens) return false;
    t.tok[t.n++] = p;
    while (*p && *p != ' ' && *p != '\t' && *p != '\r' && *p != '\n') {
      *p = upper(*p);
      ++p;
    }
  }
  return true;
}

bool is(const char* tok, const char* a, const char* b = nullptr, const char* c = nullptr) {
  return strcmp(tok, a) == 0 || (b && strcmp(tok, b) == 0) || (c && strcmp(tok, c) == 0);
}

void fail(ParseResult& r, ParseStatus s, const char* fmt, const char* arg = "") {
  r.status = s;
  snprintf(r.msg, sizeof r.msg, fmt, arg);
}

bool parseMode(const char* tok, proto::MotorMode& m) {
  if (is(tok, "SPEED", "SPD")) m = proto::MotorMode::Speed;
  else if (is(tok, "POSITION", "POS")) m = proto::MotorMode::Position;
  else if (is(tok, "CURRENT", "CUR")) m = proto::MotorMode::Current;
  else if (is(tok, "ENCODER", "ENC")) m = proto::MotorMode::Encoder;
  else return false;
  return true;
}

// Exige exatamente `want` argumentos além do mnemônico; escreve erro e retorna false se divergir.
bool needArgs(const Tokens& t, int minArgs, int maxArgs, ParseResult& r, const char* usage) {
  int have = t.n - 1;
  if (have < minArgs) {
    fail(r, ParseStatus::MissingArg, "usage: %s", usage);
    return false;
  }
  if (have > maxArgs) {
    fail(r, ParseStatus::TooManyArgs, "usage: %s", usage);
    return false;
  }
  return true;
}

bool centiArg(const char* tok, int32_t& out, ParseResult& r, const char* what) {
  if (!parseCenti(tok, out)) {
    fail(r, ParseStatus::BadArg, "bad %s (max 2 decimals)", what);
    return false;
  }
  return true;
}

}  // namespace

const char* parseStatusName(ParseStatus s) {
  switch (s) {
    case ParseStatus::Ok: return "OK";
    case ParseStatus::Empty: return "EMPTY";
    case ParseStatus::UnknownCommand: return "UNKNOWN_CMD";
    case ParseStatus::MissingArg: return "MISSING_ARG";
    case ParseStatus::BadArg: return "BAD_ARG";
    case ParseStatus::TooManyArgs: return "TOO_MANY_ARGS";
    case ParseStatus::TooLong: return "TOO_LONG";
  }
  return "?";
}

ParseResult parseLine(const char* line) {
  ParseResult r;
  if (!line) return r;
  if (strlen(line) > kMaxLine) {
    fail(r, ParseStatus::TooLong, "line longer than %s chars", "96");
    return r;
  }
  Tokens t;
  if (!tokenize(line, t)) {
    fail(r, ParseStatus::TooManyArgs, "too many tokens%s", "");
    return r;
  }
  if (t.n == 0) return r;  // Empty

  const char* c = t.tok[0];
  Command& cmd = r.cmd;
  r.status = ParseStatus::Ok;

  if (is(c, "HELP", "H", "?")) {
    cmd.cmd = Cmd::Help;
    if (!needArgs(t, 0, 1, r, "HELP [CMD|UNITS|SAFETY|EXAMPLES]")) return r;
    if (t.n == 2) {
      strncpy(cmd.topic, t.tok[1], sizeof cmd.topic - 1);
    }
  } else if (is(c, "INFO", "I")) {
    cmd.cmd = Cmd::Info;
    needArgs(t, 0, 0, r, "INFO");
  } else if (is(c, "STATUS", "ST")) {
    cmd.cmd = Cmd::Status;
    needArgs(t, 0, 0, r, "STATUS");
  } else if (is(c, "MODE", "M")) {
    cmd.cmd = Cmd::Mode;
    if (!needArgs(t, 0, 1, r, "MODE [SPEED|POSITION|CURRENT|ENCODER]")) return r;
    if (t.n == 2) {
      if (!parseMode(t.tok[1], cmd.mode)) {
        fail(r, ParseStatus::BadArg, "unknown mode '%s'", t.tok[1]);
        return r;
      }
      cmd.hasValue = true;
    }
  } else if (is(c, "SPEED", "SP", "SPD") || is(c, "POSITION", "POS", "PO") || is(c, "CURRENT", "CUR", "CU")) {
    cmd.cmd = is(c, "SPEED", "SP", "SPD") ? Cmd::Speed : (is(c, "POSITION", "POS", "PO") ? Cmd::Position : Cmd::Current);
    const char* usage = cmd.cmd == Cmd::Speed ? "SPEED [<rpm>]" : (cmd.cmd == Cmd::Position ? "POSITION [<deg>]" : "CURRENT [<mA>]");
    if (!needArgs(t, 0, 1, r, usage)) return r;
    if (t.n == 2) {
      if (!centiArg(t.tok[1], cmd.v1, r, cmd.cmd == Cmd::Speed ? "rpm" : (cmd.cmd == Cmd::Position ? "degrees" : "mA"))) return r;
      cmd.hasValue = true;
    }
  } else if (is(c, "ENCODER", "ENC")) {
    cmd.cmd = Cmd::Encoder;
    if (!needArgs(t, 0, 2, r, "ENCODER [SET <counts>]")) return r;
    if (t.n == 2) {
      fail(r, ParseStatus::MissingArg, "usage: %s", "ENCODER [SET <counts>]");
    } else if (t.n == 3) {
      if (!is(t.tok[1], "SET")) {
        fail(r, ParseStatus::BadArg, "usage: %s", "ENCODER [SET <counts>]");
        return r;
      }
      if (!parseInt32(t.tok[2], cmd.v1)) {
        fail(r, ParseStatus::BadArg, "bad %s (integer counts)", "counts");
        return r;
      }
      cmd.sub = Sub::Set;
      cmd.hasValue = true;
    }
  } else if (is(c, "ENABLE", "EN")) {
    cmd.cmd = Cmd::Enable;
    needArgs(t, 0, 0, r, "ENABLE");
  } else if (is(c, "DISABLE", "DIS")) {
    cmd.cmd = Cmd::Disable;
    needArgs(t, 0, 0, r, "DISABLE");
  } else if (is(c, "MONITOR", "MON")) {
    cmd.cmd = Cmd::Monitor;
    if (!needArgs(t, 0, 1, r, "MONITOR [<ms>|OFF]")) return r;
    cmd.u = kMonitorDefaultMs;
    if (t.n == 2) {
      if (is(t.tok[1], "OFF")) {
        cmd.sub = Sub::Off;
        cmd.u = 0;
      } else {
        uint32_t ms;
        if (!parseUint(t.tok[1], ms) || ms < kMonitorMinMs || ms > kMonitorMaxMs) {
          fail(r, ParseStatus::BadArg, "period must be %s", "50..10000 ms or OFF");
          return r;
        }
        cmd.u = ms;
      }
    }
  } else if (is(c, "LIMIT", "LIM")) {
    cmd.cmd = Cmd::Limit;
    const char* usage = "LIMIT [CURRENT <mA>|SPEED <rpm>|POSITION <min> <max>|RPOS <min> <max>|CENTER <half>]";
    if (!needArgs(t, 0, 3, r, usage)) return r;
    if (t.n == 1) return r;
    if (is(t.tok[1], "CURRENT", "CUR")) {
      cmd.sub = Sub::Current;
      if (!needArgs(t, 2, 2, r, usage) || !centiArg(t.tok[2], cmd.v1, r, "mA")) return r;
    } else if (is(t.tok[1], "SPEED", "SPD")) {
      cmd.sub = Sub::Speed;
      if (!needArgs(t, 2, 2, r, usage) || !centiArg(t.tok[2], cmd.v1, r, "rpm")) return r;
    } else if (is(t.tok[1], "POSITION", "POS")) {
      cmd.sub = Sub::Position;
      if (!needArgs(t, 3, 3, r, usage) || !centiArg(t.tok[2], cmd.v1, r, "min degrees") ||
          !centiArg(t.tok[3], cmd.v2, r, "max degrees"))
        return r;
    } else if (is(t.tok[1], "RPOS")) {
      cmd.sub = Sub::RPos;
      if (!needArgs(t, 3, 3, r, usage) || !centiArg(t.tok[2], cmd.v1, r, "min relative degrees") ||
          !centiArg(t.tok[3], cmd.v2, r, "max relative degrees"))
        return r;
    } else if (is(t.tok[1], "CENTER")) {
      cmd.sub = Sub::Center;
      if (!needArgs(t, 2, 2, r, usage) || !centiArg(t.tok[2], cmd.v1, r, "half width degrees")) return r;
    } else {
      fail(r, ParseStatus::BadArg, "usage: %s", usage);
      return r;
    }
    cmd.hasValue = true;
  } else if (is(c, "PID")) {
    cmd.cmd = Cmd::Pid;
    if (!needArgs(t, 0, 1, r, "PID [SPEED|POSITION]")) return r;
    if (t.n == 2) {
      if (is(t.tok[1], "SPEED", "SPD")) cmd.sub = Sub::Speed;
      else if (is(t.tok[1], "POSITION", "POS")) cmd.sub = Sub::Position;
      else fail(r, ParseStatus::BadArg, "usage: %s", "PID [SPEED|POSITION]");
    }
  } else if (is(c, "ERRORS", "ERR")) {
    cmd.cmd = Cmd::Errors;
    needArgs(t, 0, 0, r, "ERRORS");
  } else if (is(c, "CLEAR", "CLR")) {
    cmd.cmd = Cmd::Clear;
    needArgs(t, 0, 0, r, "CLEAR");
  } else if (is(c, "CAN")) {
    cmd.cmd = Cmd::Can;
    needArgs(t, 0, 0, r, "CAN");
  } else if (is(c, "BITRATE", "BPS")) {
    cmd.cmd = Cmd::Bitrate;
    if (!needArgs(t, 0, 1, r, "BITRATE [1000000|500000|125000|SCAN]")) return r;
    if (t.n == 2) {
      if (is(t.tok[1], "SCAN")) {
        cmd.sub = Sub::Scan;
      } else if (!parseUint(t.tok[1], cmd.u)) {
        fail(r, ParseStatus::BadArg, "bad %s", "bitrate");
        return r;
      }
      cmd.hasValue = true;
    }
  } else if (is(c, "PING")) {
    cmd.cmd = Cmd::Ping;
    needArgs(t, 0, 0, r, "PING");
  } else if (is(c, "TARGET", "ID")) {
    cmd.cmd = Cmd::Target;
    if (!needArgs(t, 0, 1, r, "TARGET [<id>]  (decimal or 0x..)")) return r;
    if (t.n == 2) {
      if (!parseUint(t.tok[1], cmd.u) || cmd.u > 0xFF) {
        fail(r, ParseStatus::BadArg, "bad %s (0..255)", "id");
        return r;
      }
      cmd.hasValue = true;
    }
  } else if (is(c, "WATCHDOG", "WDG")) {
    cmd.cmd = Cmd::Watchdog;
    if (!needArgs(t, 0, 1, r, "WATCHDOG [<ms>|OFF]")) return r;
    if (t.n == 2) {
      if (is(t.tok[1], "OFF")) {
        cmd.sub = Sub::Off;
        cmd.u = 0;
      } else {
        uint32_t ms;
        if (!parseUint(t.tok[1], ms) || ms < kWatchdogMinMs || ms > kWatchdogMaxMs) {
          fail(r, ParseStatus::BadArg, "timeout must be %s", "500..600000 ms or OFF");
          return r;
        }
        cmd.u = ms;
      }
      cmd.hasValue = true;
    }
  } else if (is(c, "ZERO")) {
    cmd.cmd = Cmd::Zero;
    if (!needArgs(t, 0, 1, r, "ZERO [CLEAR|STATUS]")) return r;
    if (t.n == 2) {
      if (is(t.tok[1], "CLEAR")) cmd.sub = Sub::Clear;
      else if (is(t.tok[1], "STATUS", "?")) cmd.sub = Sub::Status;
      else {
        fail(r, ParseStatus::BadArg, "usage: %s", "ZERO [CLEAR|STATUS]");
        return r;
      }
    }
  } else if (is(c, "RPOS", "RP")) {
    cmd.cmd = Cmd::RPos;
    if (!needArgs(t, 0, 1, r, "RPOS [<deg relative to ZERO>]")) return r;
    if (t.n == 2) {
      if (!centiArg(t.tok[1], cmd.v1, r, "relative degrees")) return r;
      cmd.hasValue = true;
    }
  } else if (is(c, "READ")) {
    cmd.cmd = Cmd::Read;
    if (!needArgs(t, 1, 1, r, "READ <index 0x7000..0x70FF>")) return r;
    if (!parseUint(t.tok[1], cmd.u) || cmd.u < 0x7000 || cmd.u > 0x70FF) {
      fail(r, ParseStatus::BadArg, "index must be %s", "0x7000..0x70FF");
      return r;
    }
    cmd.hasValue = true;
  } else if (is(c, "TRACE", "TR")) {
    cmd.cmd = Cmd::Trace;
    if (!needArgs(t, 0, 1, r, "TRACE [ON|OFF]")) return r;
    if (t.n == 2) {
      if (is(t.tok[1], "ON")) cmd.sub = Sub::On;
      else if (is(t.tok[1], "OFF")) cmd.sub = Sub::Off;
      else {
        fail(r, ParseStatus::BadArg, "usage: %s", "TRACE [ON|OFF]");
        return r;
      }
      cmd.hasValue = true;
    }
  } else {
    fail(r, ParseStatus::UnknownCommand, "unknown command '%s'", c);
  }
  return r;
}

}  // namespace rcl
