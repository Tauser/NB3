# PCB Design System — identidade visual por produto

Cada produto tem **um** arquivo de identidade (`templates/pcb-design-system.json`
preenchido e guardado no projeto). Todas as placas do produto seguem o mesmo
arquivo.

## O que padronizar

| Elemento | Definição no arquivo |
|---|---|
| Marca / produto / nome da placa | texto exato e grafia |
| Código da placa | formato, ex.: `<PRODUTO>-<PLACA>-<NNN>` |
| Revisão | formato (`REV A`, `R1.0`) e posição fixa |
| Tipografia | fonte (stroke padrão ou TrueType definido), alturas e espessuras por nível |
| Hierarquia de texto | níveis 1–5 (ver [silkscreen-standard.md](silkscreen-standard.md)) |
| Interfaces | rótulo funcional (`USB-C`, `BAT`, `SERVO 1`) + pinagem quando couber |
| Designators | altura, espessura, orientação (0°/90° apenas, leitura de baixo ou da direita) |
| Polaridade / pino 1 | símbolo único (ponto, "+", chanfro) |
| Pontos de teste | prefixo `TP` + rótulo do sinal |
| Logo | tamanho máximo, camada, posição que não invade áreas funcionais |
| Data/lote | campo reservado se o fabricante imprimir |
| Renders | cores de máscara, serigrafia e acabamento para documentação |
| Esquemático | template de folha, bloco de título, cores de barramentos |

## Princípios

- Discreto, funcional, consistente. Nada decorativo que concorra com
  informação de montagem ou manutenção.
- Não usar nome de projeto de referência, placa de avaliação ou fabricante
  de reference design como identidade.
- Nenhuma marca de certificação (CE, FCC, UL, ANATEL, RoHS etc.) sem autorização
  e evidência documental.
