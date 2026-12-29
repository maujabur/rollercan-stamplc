// Tarefa da interface local: botões (100 Hz), desenho (até 10 Hz, só quando a View muda), INA226 (1 Hz).
// Usa somente service::submit/latest. Toda a lógica está em rcl_core/ui_model (testada no host).
#pragma once
#include <stdint.h>

namespace uitask {

// fwVersion: versão do firmware do StamPLC exibida na tela DIAG.
void begin(const char* fwVersion);

// Pede uma captura do framebuffer (enviada pela serial como linhas "SCR ..."). Seguro de qualquer tarefa.
void requestCapture();

// Geometria efetiva do display após a inicialização (para INFO).
void geometry(int& w, int& h, int& rotation);

}  // namespace uitask
