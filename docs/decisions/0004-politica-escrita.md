# 0004: Política de escrita no RollerCAN

Data: 2026-12-28. Estado: aceita.

O host só envia ao motor:

- comandos `0x00` (descoberta), `0x02` (status), `0x03`/`0x04` (habilitar/desabilitar) e `0x09` (liberar stall);
- `0x11` (leitura de qualquer índice);
- `0x12` (escrita) **apenas** nos índices de `proto::isWriteAllowed()`: modo, alvos de velocidade, posição e corrente, correntes máximas e contador do encoder. São todos valores em RAM, perdidos ao desligar.

Nunca são enviados: `0x07` (CAN ID, grava flash), `0x0A` e índice `0x7002` (salvar flash), `0x0B` (bitrate do motor), `0x0C`–`0x0F` (proteções), escrita de PID, calibração (`0x7070`/`0x7071`), LED, I²C e posição estendida.

O teste `test_never_writes_forbidden_parameters_or_commands` executa todos os comandos da CLI contra o motor simulado e falha se algum quadro proibido for emitido.

Comandos como `BITRATE` e `TARGET` alteram **apenas o host**. Ampliar a lista exige uma nova decisão, um comando explícito do operador e, para flash, confirmação em duas etapas.
