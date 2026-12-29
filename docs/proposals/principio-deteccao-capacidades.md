# Proposta: princípio sobre detecção de capacidades e firmware legado

Estado: **proposta para os mantenedores**, não publicada. Data: 2026-12-28. Origem: Missão 001 de rollercan-stamplc.

## Avaliação

- **Utilidade transversal:** alta. Qualquer projeto que fale com dispositivos de firmware de terceiros (motores, sensores, controladores, módulos M5, PLCs) enfrenta a diferença entre a documentação mais recente e o que está instalado. Aqui a premissa "todo motor responde a `0x02`" fez o host declarar perda de enlace com o motor respondendo.
- **Novidade em relação ao catálogo:** relaciona-se com P001 (estados desconhecidos), P004 (degradação controlada e visível), P008 (níveis de evidência) e P018 (recuperação que não oculta degradação). Nenhum deles trata de capacidades: deduzir do comportamento o que o dispositivo sabe fazer, distinguir "não suportado" de "sem comunicação" e preservar a semântica de segurança no modo degradado.
- **Evidência:** um caso, validado em bancada por quadros CAN e explicado pelo código V2 publicado. Suficiente para propor; não para generalizar como regra.
- **Destino recomendado:** novo princípio candidato no [engineering-principles](https://github.com/maujabur/engineering-principles), que é a fonte normativa, com ponteiro no `PRINCIPLES.md` do handbook. O handbook não deve conter a redação normativa, e o próprio repositório de princípios determina que agentes propõem e mantenedores publicam.

## Texto proposto (engineering-principles, inglês, ID a atribuir pelos mantenedores)

> ### P0xx: Detect capabilities from observed behaviour, not from the newest documentation
> Documentation describes a version; the deployed device may run another. Probe the specific capability before relying on it. Distinguish "unsupported" from "unreachable" with an independent probe (e.g. discovery succeeds while a status query is silent). When falling back, keep safety semantics: missing information is reported as unknown, never as healthy, and degraded operation is visible to the operator. Record the evidence for the inferred version. Origin: motor firmware without a status command answering discovery and parameter reads. Related: P001, P004, P008, P018.

## Ponteiro proposto (handbook, `PRINCIPLES.md`)

> ## Detecção de capacidades e compatibilidade com firmware legado
> **Busca:** firmware legado, versão, compatibilidade, capacidade, fallback, protocolo, dispositivo de terceiros.
>
> Antes de depender de um comando documentado, verificar se o dispositivo instalado o suporta; separar "não suportado" de "sem comunicação" com uma sonda independente; no modo de compatibilidade, tratar a informação ausente como desconhecida e tornar a degradação visível.
>
> **Referência canônica:** (princípio a publicar). **Exemplo:** [modo legado do RollerCAN](https://github.com/maujabur/rollercan-stamplc/blob/main/docs/references/protocolo-can.md#firmware-anterior-ao-v3-observado-nesta-bancada). **Estado:** aplicado em um projeto em 2026-12-28; validado em bancada por quadros; detecção de falhas com saída ON apenas simulada.

## Como foi aplicado neste projeto

`Controller::getStatus()` tenta `0x02`. Se não houver resposta, mas `0x11` responder, o host marca `legacyFw`, emite `! LEGACY_FW` com a evidência e passa a montar o estado por leituras. Os bits de falha ausentes viram `fault=unknown`, e não `none`. Quando a falha vem de uma resposta a comando, e não de uma consulta, a origem é indicada (`from_last_command_reply`).
