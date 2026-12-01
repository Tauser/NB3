# Workflow: failure-analysis

**Entradas**: sintoma observado (quem, quando, condições, frequência), placa e
revisão, firmware, medições disponíveis.
**Pré-condições**: segurança: limitar corrente; não energizar placa com dano
visível sem inspeção.
**Ferramentas**: esquemático/PCB (readonly), mapa de diagnóstico, DFMEA,
medições do usuário.

## Sequência

1. Descrever o sintoma com precisão; reproduzir; registrar condições.
2. Hipóteses a partir do esquemático, layout e DFMEA, ordenadas por
   probabilidade e facilidade de teste.
3. Teste discriminante para cada hipótese (medição que separa uma da outra).
4. Causa raiz confirmada por evidência (`MEAS`), não por plausibilidade.
5. Correção: retrabalho imediato e/ou ECO para a próxima revisão.
6. Verificação da correção.
7. Lição aprendida (`templates/lessons-learned.md`) — vira regra só após
   revisão e se for generalizável.

**Evidências**: medições (`MEAS`) de cada teste discriminante, fotos, capturas de osciloscópio, DFMEA atualizado.
**Aceite**: causa raiz com evidência; correção verificada; DFMEA atualizado.
**Bloqueadores**: falta de reprodução → registrar como intermitente com o que foi
excluído.
**Recuperação**: n/a.
