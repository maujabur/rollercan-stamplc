# Referências e versões consultadas

Consulta em **2026-12-28**. Commits fixos permitem reproduzir a leitura; links correntes servem para uso.

| Referência | Versão / commit / data | Uso neste projeto |
| --- | --- | --- |
| [M5Unit-Roller](https://github.com/m5stack/M5Unit-Roller) (biblioteca Arduino) | `963e6a8c7c0d77ca374328ea7cd914fc13976c6d` (2026-12-24), `library.properties` 0.0.4, MIT | Fonte secundária do protocolo; exemplos CAN (`examples/can/*`). Não é dependência de build ([decisão 0002](../decisions/0002-biblioteca-vs-driver-proprio.md)) |
| [M5Unit-RollerCAN-Internal-FW](https://github.com/m5stack/M5Unit-RollerCAN-Internal-FW) | `5410e37b6910eb3a80c7446bdfbdd3ce93893389` (2026-11-13, "Update firmware V4"); V3 em `bc7d1e2` (2026-08-24). MIT, com partes de terceiros (SmartKnob Apache-2.0, PID_Controller GPLv3, u8g2 BSD) | Protocolo em `protocol/` (doc. V3.1); código STM32G431; binários V3 e V4 |
| [M5StamPLC](https://github.com/m5stack/M5StamPLC) (biblioteca) | `aebe5711205618ec65e885d6e2d93c5c751c23ef` (2026-10-29), `library.json` 1.2.1, MIT | Pinagem (`src/pin_config.h`), `can_init()`, exemplos de botões e display. Não é dependência de build nesta missão |
| PDF *Unit-RollerCAN CAN Control Protocol* (EN), link da página de uso | <https://m5stack-doc.oss-cn-shenzhen.aliyuncs.com/779/Unit-RollerCAN-CAN-Protocol-EN.pdf>, sha256 `d85d689e…229b6f`, sem versão impressa | Fonte primária dos exemplos de quadros usados nos testes |
| PDF *UnitBLDC CAN 协议 V1 20241011* (EN), link da página do produto | sha256 `34c99ba8…1784d1` | Versão anterior; não usada além de conferência |
| `protocol/M5Stack-Unit-RollerCAN-CAN-Protocol.md` (no repositório do firmware interno) | Documento V3.1, 2026-08-24, para firmware V3 | Fonte primária para registradores `0x7060+`, layouts de resposta e regras de erro |
| [Unit RollerCAN – guia de uso](https://docs.m5stack.com/en/guide/unit_rollercan/usage) | página consultada em 2026-12-28 | Alimentação 6–16 V, modos, bitrates (1M/500k/125k), ID padrão 0xA8, 36000 = 360° |
| [Unit RollerCAN – produto](https://docs.m5stack.com/en/unit/Unit_RollerCAN) | idem | Links para protocolos e esquemas |
| [StamPLC – produto](https://docs.m5stack.com/en/core/StamPLC) | idem | PinMap PWR-CAN (G42 TX, G43 RX), nota de alimentação (PWR-CAN = entrada; usar 6–16 V com Roller), exemplo PlatformIO, modo download |
| [STM32 internal FW upgrade](https://docs.m5stack.com/en/guide/common/stm32_internal_fw_upgrade) | idem | Procedimento oficial de atualização (documentado, **não executado**) |
| [engineering-handbook](https://github.com/maujabur/engineering-handbook) | `df5ca6c95f49e63c65b25c390880d5efa19db99f` (2026-12-27) | Orientações de consulta e contribuição |

## Divergências encontradas entre fontes

- **Pinos CAN:** os exemplos do M5Unit-Roller usam `beginCAN(1000000, 16, 17)` (outro host). No StamPLC os pinos são **TX 42 / RX 43** (página do StamPLC e `pin_config.h`). Documentado pelo fabricante; os pinos foram usados no firmware, mas a comunicação ainda não foi validada em bancada.
- **Versão do firmware interno:** o protocolo V3.1 diz que `0x7060` retorna "fixo 3"; o código atual (`can_protocol.c`, commit `5410e37`) define `FIRMWARE_VERSION 4`. Um motor de fábrica pode ter V2 (sem `0x7060`), V3 ou V4. **Versão do RollerCAN desta bancada:** anterior ao V3, com comportamento idêntico ao da V2 publicada (inferido por quadros em 2026-12-28; ver [experimento](../experiments/2026-12-28-bancada-12v.md)).
- **Mapa de bits de falha:** o PDF lista "bit16 sobretensão, bit17 travamento, bit18 fora de faixa" (com um "bit18" duplicado no texto); o doc V3.1 confirma bit16/17/18. O firmware segue o V3.1.
- **Exemplo oficial `motor.ino`:** chama `setSaveFlash` e `setMotorID` (grava flash e altera o ID) e executa movimentos sem confirmação. **Não deve ser usado nesta bancada** sem adaptação.
