# Plano de Testes — Sincronismo, Detecção de Colisão e Integridade de Dados

> **Projeto:** Sincronismo, Detecção de Colisão e Integridade de Dados  
> **Plataforma:** duas placas FRDM-KL25Z com Zephyr RTOS  
> **Comunicação:** UART entre as placas  
> **Versão do documento:** 1.0  
> **Data:** ____/____/______  
> **Responsáveis:** ______________________________________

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
# Testes de Aceitação

## 1. Objetivo específico

Consolidar a verificação dos requisitos do projeto e avaliar se a versão integrada atende aos comportamentos esperados para demonstração e entrega.

## 2. Casos de teste

### TA-01 — Requisitos de sincronismo

**Pré-condições:** Testes unitários e de integração de sincronismo executados.

**Procedimento:**
1. Revisar os resultados de TU-01 a TU-07 e TI-01 a TI-05.
2. Conferir as evidências e registrar pendências.

**Resultado esperado:** As duas placas alternam entre TX e RX de forma coerente, com confirmação e timeout tratados conforme a especificação.

| Resultado obtido | Situação | Evidência | Observações |
|---|---|---|---|
| | Não executado | | |

### TA-02 — Requisitos de detecção e recuperação de colisão

**Pré-condições:** Mecanismo de colisão implementado e testes correspondentes executados.

**Procedimento:**
1. Revisar TI-06 a TI-08 e TS-02.
2. Conferir as evidências de detecção e recuperação.

**Resultado esperado:** O comportamento de colisão e recuperação atende à política definida e foi demonstrado por testes repetíveis.

| Resultado obtido | Situação | Evidência | Observações |
|---|---|---|---|
| | Não executado | | |

### TA-03 — Requisitos de integridade dos dados

**Pré-condições:** Mecanismo de integridade implementado e testes TI-09 a TI-12 executados.

**Procedimento:**
1. Revisar o algoritmo e o formato do pacote documentados.
2. Conferir os resultados de pacotes válidos e inválidos.
3. Verificar se a recepção rejeita ou sinaliza dados corrompidos.

**Resultado esperado:** A integridade é verificada e alterações/campos de verificação inválidos são detectados conforme a especificação.

| Resultado obtido | Situação | Evidência | Observações |
|---|---|---|---|
| | Não executado | | |

### TA-04 — Documentação e evidências

**Pré-condições:** Todos os testes aplicáveis foram executados.

**Procedimento:**
1. Conferir se cada teste possui situação, resultado obtido e evidência ou justificativa para ausência.
2. Verificar se falhas e limitações conhecidas estão registradas.

**Resultado esperado:** A documentação permite compreender o procedimento, reproduzir os testes e identificar o resultado de cada requisito.

| Resultado obtido | Situação | Evidência | Observações |
|---|---|---|---|
| | Não executado | | |

### TA-05 — Demonstração integrada

**Pré-condições:** Versão final do firmware instalada e condições de referência registradas.

**Procedimento:**
1. Demonstrar inicialização das duas placas.
2. Demonstrar alternância TX/RX.
3. Demonstrar timeout.
4. Demonstrar colisão e recuperação.
5. Demonstrar detecção de pacote inválido, caso a etapa de integridade esteja concluída.

**Resultado esperado:** O sistema demonstra os requisitos implementados de ponta a ponta, sem ocultar funcionalidades pendentes.

| Resultado obtido | Situação | Evidência | Observações |
|---|---|---|---|
| | Não executado | | |

## 3. Resumo dos resultados

| ID | Situação | Observação / referência da evidência |
|---|---|---|
| TA-01 | Não executado | |
| TA-02 | Não executado | |
| TA-03 | Não executado | |
| TA-04 | Não executado | |
| TA-05 | Não executado | |

## 4. Conclusão

Preencher após a execução. Registrar quais testes foram aprovados, reprovados, parciais ou bloqueados e indicar eventuais correções necessárias.
