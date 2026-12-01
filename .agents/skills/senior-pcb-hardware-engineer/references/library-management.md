# Qualidade das bibliotecas CAD

Nenhuma biblioteca de terceiros é confiável por padrão (inclusive populares,
SnapEDA/Ultra Librarian/EasyEDA/fabricante). Footprint crítico (CI fine-pitch,
QFN com EP, conector, módulo RF, indutor de potência) é conferido contra o
**desenho do datasheet oficial**.

## Símbolo

Número e nome de cada pino vs datasheet (tabela de pinos); electrical type
(power, input, output, I/O, passive, open-collector); pinos de alimentação
ocultos proibidos; partes múltiplas coerentes; parâmetros (MPN, fabricante,
datasheet).

## Footprint

| Item | Verificação |
|---|---|
| Pads | quantidade, numeração, dimensões, pitch, posição (contra datasheet / IPC-7351 densidade nominal salvo justificativa) |
| EP | dimensões, paste em janelas (50–80 % de cobertura conforme fabricante do CI), vias térmicas |
| Solder mask | expansão compatível com o perfil; dam entre pads fine-pitch possível? |
| Paste | redução/abertura em EP e pads grandes |
| Courtyard | presente, envolvendo corpo + pads com folga (IPC: ~0,25 mm nominal — confirmar) |
| Assembly/fab outline | corpo real, marca de pino 1 |
| Silk | fora dos pads, pino 1 visível após montagem |
| Origem | centro do corpo (padrão pick-and-place) |
| Rotação | orientação zero conforme convenção do montador (IPC-7351 zero rotation) — divergências viram tabela de correção no PnP |
| Altura | definida e igual ao datasheet |
| STEP | alinhado ao footprint (pino 1 e eixos), dimensões conferidas contra o desenho, não "parecido" |

## Ferramentas

- Altium (MCP, Altium aberto): `lib_check_pcblib`, `lib_check_schlib`,
  `lib_audit_footprint_vs_datasheet`, `lib_audit_footprint_vs_package`,
  `lib_audit_footprint_policies`, `lib_get_pad_geometry`, `lib_verify_ipc_names`.
- Offline (MCP): `footprint_check_package`, `footprint_compare_pinout`,
  `footprint_check_3d_model`, `footprint_render_package`.
- Harness: `scripts/validate_footprints.py` para `.kicad_mod` contra uma
  especificação JSON extraída do datasheet.

## Registro

Cada footprint crítico tem uma linha em `templates/footprint-review.md` com fonte
(datasheet + revisão + página), resultado e quem conferiu. Footprint aprovado
entra no catálogo de aprovados do projeto; mudança posterior exige ECO.
