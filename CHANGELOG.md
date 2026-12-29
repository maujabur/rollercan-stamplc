# Changelog (firmware de bancada)

## 0.2.2 (2026-12-28)
- Texto do `ENCODER`/HELP: ~43,8 detentes por volta, confirmado em bancada (220 em ~5 voltas).

## 0.2.1 (2026-12-28)
- Aviso de que o modo POSITION não tem limite de velocidade no motor (limitado só pela corrente).
- `ENCODER` reportado como índice de detente do modo háptico, não ângulo.

## 0.2.0 (2026-12-28)
- Suporte a RollerCAN com firmware anterior ao V3 (sem consulta de status `0x02`), observado nesta bancada.
- Comando `TRACE ON|OFF` (quadros CAN TX/RX).
- `ENABLE` recusado antes do envio se as respostas às escritas de neutralização indicarem falha.

## 0.1.0 (2026-12-28)
- Primeira versão: CLI serial, driver CAN (TWAI), controller com segurança, testes no host.
