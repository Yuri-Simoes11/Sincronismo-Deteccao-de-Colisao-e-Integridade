# Plano de Testes — Sincronismo, Detecção de Colisão e Integridade de Dados

## 1. Objetivo

Este documento descreve os testes destinados a verificar o funcionamento do sistema de comunicação entre duas placas FRDM-KL25Z, incluindo sincronismo entre transmissão e recepção, confirmação de comandos, tratamento de timeout, detecção e recuperação de colisões e, quando implementado, verificação da integridade dos dados.

## 2. Condições de referência

Preencher ou confirmar estas informações antes da execução dos testes.

| Item | Configuração |
|---|---|
| Placa A | FRDM-KL25Z |
| Placa B | FRDM-KL25Z |
| RTOS | Zephyr |
| Interface de comunicação | UART |
| Taxa de transmissão | 115200 baud (confirmar na configuração final) |
| Formato UART | 8N1 (confirmar na configuração final) |
| Botão de alternância | PTB0 em cada placa (confirmar montagem) |
| GND comum | Sim |
| Identificação da placa A | PLACA_A |
| Identificação da placa B | PLACA_B |

### 2.1 Ligações físicas

- TX da placa A conectado ao RX da placa B.
- TX da placa B conectado ao RX da placa A.
- GND da placa A conectado ao GND da placa B.
- Botão de cada placa conectado conforme o circuito definido no firmware (referência atual: PTB0 com pull-up interno e botão para GND).

**Observação:** conferir a pinagem efetivamente utilizada no firmware e na montagem antes de iniciar. Não presumir que os pinos estão corretos apenas pela configuração acima.

## 3. Regras para execução e registro

1. Executar os testes com as duas placas identificadas fisicamente como A e B.
2. Registrar a versão/commit do firmware utilizado.
3. Não preencher o resultado obtido antes da execução.
4. Salvar logs, fotografias ou vídeos na pasta `evidencias/`, usando o ID do teste no nome do arquivo.
5. Se o resultado diferir do esperado, marcar como **Reprovado** ou **Parcial**, descrever o comportamento observado e anexar evidência.
6. Repetir o teste quando necessário e registrar cada tentativa, sem apagar resultados anteriores.

## 4. Legenda de situação

| Situação | Significado |
|---|---|
| Não executado | O teste ainda não foi realizado |
| Aprovado | O resultado observado corresponde ao esperado |
| Reprovado | O resultado observado não corresponde ao esperado |
| Parcial | Parte do comportamento esperado foi atendida |
| Bloqueado | Não foi possível executar por dependência ou problema externo |

## 5. Identificação da execução

| Informação | Registro |
|---|---|
| Data e horário | |
| Responsável pela execução | |
| Commit/versão do firmware da placa A | |
| Commit/versão do firmware da placa B | |
| Instrumentos utilizados | |
| Observações gerais | |

---
# Testes de Sistema

## 1. Objetivo específico

Verificar o comportamento do conjunto completo em condições próximas às de utilização, incluindo operação prolongada, reinicializações e falhas de conexão.

## 2. Casos de teste

### TS-01 — Operação completa com alternâncias repetidas

**Pré-condições:** Firmware integrado instalado nas duas placas e ligações conferidas.

**Procedimento:**
1. Ligar as duas placas.
2. Realizar alternâncias sucessivas por pelo menos cinco minutos.
3. Registrar estados, mensagens e eventuais falhas.

**Resultado esperado:** O sistema opera durante o período definido sem travamentos nem divergência persistente de estado.

| Resultado obtido | Situação | Evidência | Observações |
|---|---|---|---|
| | Não executado | | |

### TS-02 — Operação com colisões repetidas

**Pré-condições:** Detecção e recuperação de colisão implementadas.

**Procedimento:**
1. Provocar colisões em diferentes momentos da operação.
2. Registrar se cada colisão foi detectada e quanto tempo levou para recuperar.
3. Repetir pelo menos cinco vezes.

**Resultado esperado:** As colisões são tratadas conforme a política definida e o sistema retorna a um estado operacional conhecido.

| Resultado obtido | Situação | Evidência | Observações |
|---|---|---|---|
| | Não executado | | |

### TS-03 — Operação prolongada

**Pré-condições:** Sistema integrado em condição normal.

**Procedimento:**
1. Manter as placas em funcionamento por pelo menos 30 minutos.
2. Realizar alternâncias periódicas.
3. Monitorar travamentos, perda de comunicação e estados inconsistentes.

**Resultado esperado:** Não ocorrem falhas que interrompam a operação; qualquer erro observado é registrado e analisado.

| Resultado obtido | Situação | Evidência | Observações |
|---|---|---|---|
| | Não executado | | |

### TS-04 — Reinicialização de uma placa durante a operação

**Pré-condições:** Sistema em comunicação estável.

**Procedimento:**
1. Manter as duas placas em funcionamento.
2. Reiniciar somente a placa B e observar a recuperação.
3. Repetir reiniciando somente a placa A.

**Resultado esperado:** O comportamento após reinicialização corresponde à política documentada. Se for necessária intervenção manual, registrar o procedimento e a limitação.

| Resultado obtido | Situação | Evidência | Observações |
|---|---|---|---|
| | Não executado | | |

### TS-05 — Desconexão e reconexão durante a operação

**Pré-condições:** Sistema em funcionamento e acesso às conexões UART.

**Procedimento:**
1. Desconectar um dos fios de comunicação durante a operação.
2. Observar timeout e comportamento das placas.
3. Reconectar o fio e executar uma nova solicitação.

**Resultado esperado:** A falha de comunicação é identificada e o comportamento após reconexão é previsível e documentado.

| Resultado obtido | Situação | Evidência | Observações |
|---|---|---|---|
| | Não executado | | |

### TS-06 — Comportamento dos indicadores visuais

**Pré-condições:** LEDs configurados para representar os estados do protocolo.

**Procedimento:**
1. Observar os LEDs durante TX, RX, espera de ACK, timeout, colisão e recuperação.
2. Comparar cada indicação com a tabela de estados definida no firmware.

**Resultado esperado:** Os indicadores correspondem aos estados reais, sem sinalização contraditória.

| Resultado obtido | Situação | Evidência | Observações |
|---|---|---|---|
| | Não executado | | |

## 3. Resumo dos resultados

| ID | Situação | Observação / referência da evidência |
|---|---|---|
| TS-01 | Não executado | |
| TS-02 | Não executado | |
| TS-03 | Não executado | |
| TS-04 | Não executado | |
| TS-05 | Não executado | |
| TS-06 | Não executado | |

## 4. Conclusão

Preencher após a execução. Registrar quais testes foram aprovados, reprovados, parciais ou bloqueados e indicar eventuais correções necessárias.
