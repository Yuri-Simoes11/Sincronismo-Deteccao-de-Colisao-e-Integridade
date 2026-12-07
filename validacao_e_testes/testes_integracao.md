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
| Taxa de transmissão | 115200 baud |
| Formato UART | 8N1 (confirmar na configuração final) |
| Botão de alternância | PTB0 em cada placa |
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
# Testes de Integração

## 1. Objetivo específico

Verificar a interação entre as placas A e B, incluindo a troca de comandos, confirmação por ACK, tratamento de timeout, colisão e integridade dos pacotes.

## 1.1 Observações sobre a etapa de integridade

Os testes TI-09 a TI-12 são **pendentes da implementação do mecanismo de integridade** pela pessoa responsável por essa etapa. O algoritmo (CRC-8, checksum ou outro), o formato final do pacote e a política de retransmissão/rejeição devem ser documentados antes da execução. Não considerar esses testes aprovados enquanto a funcionalidade não estiver implementada e validada.


## 2. Casos de teste

### TI-01 — Alternância solicitada pela placa A

**Pré-condições:** Placas A e B conectadas corretamente; A em TX e B em RX.

**Procedimento:**
1. Pressionar o botão da placa A uma vez.
2. Observar a troca de mensagens e os LEDs/estados das duas placas.

**Resultado esperado:** A solicitação é processada, B assume o papel de transmissora e a confirmação é recebida pela A; os estados finais ficam coerentes.

| Resultado obtido | Situação | Evidência | Observações |
|---|---|---|---|
| | Não executado | | |

### TI-02 — Alternância solicitada pela placa B

**Pré-condições:** Placas A e B conectadas corretamente e em estados complementares.

**Procedimento:**
1. Pressionar o botão da placa B uma vez.
2. Observar a troca de mensagens e os estados finais.

**Resultado esperado:** A alternância ocorre conforme a regra do protocolo e as duas placas permanecem sincronizadas.

| Resultado obtido | Situação | Evidência | Observações |
|---|---|---|---|
| | Não executado | | |

### TI-03 — Alternâncias consecutivas

**Pré-condições:** Comunicação estável e nenhuma placa em estado de colisão ou aguardando ACK.

**Procedimento:**
1. Alternar o controle entre as placas consecutivas vezes.
2. Registrar a sequência de estados TX/RX.

**Resultado esperado:** Cada solicitação válida é confirmada e não há divergência persistente entre os estados das placas.

| Resultado obtido | Situação | Evidência | Observações |
|---|---|---|---|
| | Não executado | | |

### TI-04 — Perda do caminho de retorno

**Pré-condições:** Sistema em funcionamento e acesso aos fios de comunicação.

**Procedimento:**
1. Iniciar uma alternância.
2. Desconectar temporariamente o fio que transporta o ACK para a placa solicitante.
3. Aguardar o timeout e registrar o comportamento.

**Resultado esperado:** A placa solicitante identifica a ausência de confirmação e não considera a alternância concluída sem ACK.

| Resultado obtido | Situação | Evidência | Observações |
|---|---|---|---|
| | Não executado | | |

### TI-05 — Restabelecimento da comunicação

**Pré-condições:** Um teste anterior pode ser executado com o fio de comunicação desconectado.

**Procedimento:**
1. Reconectar o fio removido.
2. Executar uma nova solicitação de alternância.
3. Observar se o protocolo volta a responder.

**Resultado esperado:** Com a ligação restabelecida, uma nova transação válida pode ser concluída. Se houver necessidade de reinicialização, registrar como limitação.

| Resultado obtido | Situação | Evidência | Observações |
|---|---|---|---|
| | Não executado | | |

### TI-06 — Solicitações simultâneas

**Pré-condições:** As duas placas conectadas, em condição estável e com os dois botões acessíveis.

**Procedimento:**
1. Colocar os dois operadores (ou um operador com acesso aos dois botões) em posição.
2. Pressionar os botões das placas A e B o mais simultaneamente possível.
3. Repetir o procedimento pelo menos cinco vezes, registrando cada tentativa.

**Resultado esperado:** O mecanismo identifica a condição de disputa conforme os critérios definidos pelo protocolo. Registrar também casos em que a colisão não for detectada; o resultado deve ser avaliado, não presumido.

| Resultado obtido | Situação | Evidência | Observações |
|---|---|---|---|
| | Não executado | | |

### TI-07 — Propagação da indicação de colisão

**Pré-condições:** Condição de colisão provocada ou comando de colisão disponível para teste.

**Procedimento:**
1. Provocar uma colisão.
2. Observar as duas placas e os indicadores/logs disponíveis.

**Resultado esperado:** As placas envolvidas reconhecem o estado de colisão de acordo com a política de sinalização implementada.

| Resultado obtido | Situação | Evidência | Observações |
|---|---|---|---|
| | Não executado | | |

### TI-08 — Recuperação após colisão

**Pré-condições:** Colisão detectada e mecanismo de recuperação habilitado.

**Procedimento:**
1. Provocar uma colisão.
2. Aguardar o intervalo de recuperação configurado.
3. Observar a negociação e o estado final das placas.

**Resultado esperado:** A recuperação segue a política especificada; na política atual, a placa A deve reassumir TX e a placa B deve permanecer/retornar a RX. Confirmar por evidências.

| Resultado obtido | Situação | Evidência | Observações |
|---|---|---|---|
| | Não executado | | |

### TI-09 — Recepção de pacote íntegro

**Pré-condições:** Mecanismo de integridade implementado e firmware das duas placas compatível.

**Procedimento:**
1. Transmitir um pacote com dados e campo de verificação calculado corretamente.
2. Observar a validação na placa receptora.

**Resultado esperado:** O pacote é identificado como válido e os dados são aceitos.

| Resultado obtido | Situação | Evidência | Observações |
|---|---|---|---|
| | Não executado | | |

### TI-10 — Detecção de alteração nos dados

**Pré-condições:** Mecanismo de integridade implementado e método controlado para alterar um byte do pacote.

**Procedimento:**
1. Transmitir um pacote válido.
2. Alterar intencionalmente um byte dos dados sem atualizar o campo de verificação.
3. Observar o resultado na receptora.

**Resultado esperado:** A receptora detecta a inconsistência e rejeita ou sinaliza o pacote inválido conforme a especificação.

| Resultado obtido | Situação | Evidência | Observações |
|---|---|---|---|
| | Não executado | | |

### TI-11 — Detecção de campo de verificação incorreto

**Pré-condições:** Mecanismo de integridade implementado.

**Procedimento:**
1. Transmitir um pacote com dados corretos, mas campo CRC/checksum deliberadamente incorreto.
2. Observar o tratamento na receptora.

**Resultado esperado:** A receptora identifica a falha de integridade e não aceita silenciosamente o pacote.

| Resultado obtido | Situação | Evidência | Observações |
|---|---|---|---|
| | Não executado | | |

### TI-12 — Validação de pacotes consecutivos

**Pré-condições:** Mecanismo de integridade implementado e comunicação estável.

**Procedimento:**
1. Transmitir uma sequência contendo pacotes válidos e pelo menos um pacote inválido.
2. Observar individualmente a validação de cada pacote.

**Resultado esperado:** Cada pacote é validado de forma independente; pacotes válidos são aceitos e inválidos são tratados conforme a especificação.

| Resultado obtido | Situação | Evidência | Observações |
|---|---|---|---|
| | Não executado | | |

## 3. Resumo dos resultados

| ID | Situação | Observação / referência da evidência |
|---|---|---|
| TI-01 | Não executado | |
| TI-02 | Não executado | |
| TI-03 | Não executado | |
| TI-04 | Não executado | |
| TI-05 | Não executado | |
| TI-06 | Não executado | |
| TI-07 | Não executado | |
| TI-08 | Não executado | |
| TI-09 | Não executado | |
| TI-10 | Não executado | |
| TI-11 | Não executado | |
| TI-12 | Não executado | |

## 4. Conclusão

Preencher após a execução. Registrar quais testes foram aprovados, reprovados, parciais ou bloqueados e indicar eventuais correções necessárias.
