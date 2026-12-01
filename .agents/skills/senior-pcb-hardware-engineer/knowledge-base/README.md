# Hardware Knowledge Base

Conhecimento reutilizável entre projetos. Cada entrada é um arquivo em
`entries/` com o formato de [entry-template.md](entry-template.md).

## Maturidade (não promover sem evidência)

| Nível | Significado |
|---|---|
| Referência documental | tirado de datasheet / app note / placa de avaliação; não analisado por nós |
| Analisado | cálculos ou revisão feitos por nós |
| Simulado | simulação com ferramenta, modelo e arquivo registrados |
| Prototipado | montado em protótipo |
| Medido | medições físicas registradas |
| Validado em produto | passou DVT num produto |
| Validado em produção | passou PVT / produção |

Circuito não testado nunca é "validado".

## Categorias

Circuitos validados · reference designs · componentes aprovados · footprints
aprovados · padrões de projeto · alimentação · microcontroladores · USB · áudio ·
sensores · controle de motores · proteções · baterias · comunicação · RF ·
falhas conhecidas · lições aprendidas.

## Aprendizado contínuo

1. Lição nasce no projeto (`lessons-learned.md` do projeto, template
   `templates/lessons-learned.md`): problema, causa, detecção, correção, regra
   preventiva proposta, aplicabilidade, evidências, limitações.
2. Revisão: a regra é generalizável? Tem evidência além de um caso? Conflita com
   alguma referência?
3. Só então entra aqui (como entrada) ou numa referência (como regra), citando a
   origem. Experiência isolada não vira regra universal.

## Índice

| Entrada | Categoria | Maturidade |
|---|---|---|
| [esp32-module-integration](entries/esp32-module-integration.md) | microcontroladores / RF | Referência documental |
| [connector-reverse-protection](entries/connector-reverse-protection.md) | proteções | Referência documental |
