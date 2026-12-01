# Workflow: component-selection (COMPONENT_ENGINEERING)

**Entradas**: função do componente, requisitos elétricos/mecânicos/térmicos,
montador, volume.
**Pré-condições**: requisitos do bloco definidos (DR0).
**Ferramentas**: `part_search`, `part_fetch`, `datasheet_fetch`,
`datasheet_find_pages`, `datasheet_view_page` (MCP); sites de distribuidores
autorizados; ActiveBOM (Altium aberto); `templates/component-selection.md`.

## Sequência

1. Escrever os critérios **eliminatórios** e os pesos antes de procurar.
2. Levantar 2–5 candidatos de fabricantes reconhecidos
   ([component-selection.md](../references/component-selection.md)).
3. Para cada um: datasheet oficial (URL + revisão), limites, condição real,
   derating ([component-derating.md](../references/component-derating.md)),
   ciclo de vida, estoque/lead time/MOQ/preço **com data**, encapsulamento,
   footprint e 3D disponíveis, compatibilidade com o montador.
4. Eliminar reprovados; pontuar aprovados.
5. Escolher; registrar alternativa(s) e se são substitutas diretas ou exigem ECO.
6. Atualizar approved parts list. Parâmetros no CAD (MPN, fabricante, datasheet)
   só com autorização e via ECO se já houver baseline.

**Evidências**: matriz preenchida; links e datas.
**Aceite**: nenhum eliminatório violado; margens justificadas; ciclo de vida
Active (ou exceção justificada).
**Bloqueadores**: sem datasheet oficial; NRND/EOL sem alternativa.
**Recuperação**: manter a peça anterior até a ECO ser aprovada.
