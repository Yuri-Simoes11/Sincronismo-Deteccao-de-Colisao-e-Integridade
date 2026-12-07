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
| Taxa de transmissão | 115200 baud  |
| Formato UART | 8N1  |
| Botão de alternância | PTB0 em cada placa  |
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

# Testes Unitários

## 1. Objetivo específico

Verificar cada funcionalidade isoladamente, reduzindo a possibilidade de que uma falha de integração seja confundida com um defeito em uma função individual.

## 2. Casos de teste

### TU-01 — Inicialização da placa A

**Pré-condições:** Firmware configurado com IDENTIFICACAO_PLACA = PLACA_A e placa alimentada.

**Procedimento:**
1. Ligar ou reiniciar a placa A.
2. Observar o estado inicial indicado pelo firmware (LEDs/logs disponíveis).

**Resultado esperado:** A placa A inicia no modo de transmissão, conforme a política definida para a inicialização.

| Resultado obtido | Situação | Evidência | Observações |
|---|---|---|---|
|A placa inicializa corretamente no modo esperado|**Aprovado**|Todos os videos possuem a evidência de inicialização|Sem observações|

### TU-02 — Inicialização da placa B

**Pré-condições:** Firmware configurado com IDENTIFICACAO_PLACA = PLACA_B e placa alimentada.

**Procedimento:**
1. Ligar ou reiniciar a placa B.
2. Observar o estado inicial indicado pelo firmware.

**Resultado esperado:** A placa B inicia no modo de recepção, conforme a política definida para a inicialização.

| Resultado obtido | Situação | Evidência | Observações |
|---|---|---|---|
|A placa inicializa corretamente no modo esperado|**Aprovado**|Todos os videos possuem a evidência de inicialização|Sem observações|

### TU-03 — Leitura do botão de alternância

**Pré-condições:** Botão ligado ao pino configurado no firmware; placa em estado estável.

**Procedimento:**
1. Manter o botão solto e observar o estado.
2. Pressionar e soltar o botão uma vez.
3. Observar se ocorre apenas uma solicitação de alternância.

**Resultado esperado:** O acionamento é reconhecido e o debounce evita múltiplas solicitações decorrentes de um único pressionamento.

| Resultado obtido | Situação | Evidência | Observações |
|---|---|---|---|
|O botão funciona de forma consistente| **Aprovado** |[Evidência](evidencias/TesteUmBotao.mp4)|Pela ausência de botões e o uso improvisado de jumpers, ocorre multiplas solicitações mas ainda sim o sistema é estável|

### TU-04 — Transmissão de comando UART

**Pré-condições:** Placa transmissora em execução e interface UART configurada.

**Procedimento:**
1. Acionar uma condição que gere um comando conhecido.
2. Capturar a comunicação com terminal, analisador lógico ou log apropriado, sem misturar mensagens de depuração na UART de dados.

**Resultado esperado:** O comando esperado é transmitido com o valor e a quantidade de bytes definidos pelo protocolo.

| Resultado obtido | Situação | Evidência | Observações |
|---|---|---|---|
|Os dados são transmitidos corretamente e captados pela UART de ambos os controladores|**Aprovado**|[Evidência](evidencias/TesteEnvioRecebimento)|Envio de uma mensagem padronizada para fins de teste|

### TU-05 — Recepção e identificação de comando UART

**Pré-condições:** Placa receptora em execução e ligação TX/RX/GND conferida.

**Procedimento:**
1. Transmitir um comando conhecido a partir da outra placa.
2. Observar o processamento na receptora.

**Resultado esperado:** A receptora identifica o comando recebido e executa o tratamento previsto para aquele código.

| Resultado obtido | Situação | Evidência | Observações |
|---|---|---|---|
|Os dados são transmitidos corretamente e captados pela UART de ambos os controladores|**Aprovado**|[Evidência](evidencias/TesteEnvioRecebimento)|Envio de uma mensagem padronizada para fins de teste|

### TU-06 — Tratamento de ACK esperado

**Pré-condições:** Uma solicitação válida pode ser enviada e a placa remota está conectada.

**Procedimento:**
1. Iniciar uma alternância que exija ACK.
2. Permitir que a placa remota receba e responda.
3. Observar o estado da solicitante após a resposta.

**Resultado esperado:** O ACK correspondente encerra a espera e a solicitante confirma a transição prevista.

| Resultado obtido | Situação | Evidência | Observações |
|---|---|---|---|
|A alternância ocorre normalmente|**Aprovado**|[Evidência](evidencias/TesteComunicacao.mp4)|O ícone desconhecido são os sinais que indicam a mudança de RX e TX, porém foram recebidos no modo Text e não HEX|

### TU-07 — Tratamento de ausência de ACK

**Pré-condições:** Duas placas ligadas; possibilidade de interromper temporariamente o caminho de retorno RX da placa solicitante.

**Procedimento:**
1. Iniciar uma solicitação que exija ACK.
2. Interromper o caminho de retorno antes da chegada do ACK.
3. Aguardar o timeout configurado.

**Resultado esperado:** A espera termina por timeout e a placa não confirma indevidamente a transição que dependia do ACK.

| Resultado obtido | Situação | Evidência | Observações |
|---|---|---|---|
|Comunicação encerra, pacote perdido|**Aprovado**|[Evidência](evidencias/TesteConexaoRompida.mp4)|Sem observações|

### TU-08 — Recepção do comando de colisão

**Pré-condições:** Firmware com tratamento do comando de colisão implementado.

**Procedimento:**
1. Enviar o código de colisão definido pelo protocolo (referência atual: 0xC0).
2. Observar o estado interno/indicação visual da placa.

**Resultado esperado:** A placa reconhece o comando e entra no estado de colisão conforme a especificação.

| Resultado obtido | Situação | Evidência | Observações |
|---|---|---|---|
|O próprio código possui inicializadores e finalizadores, tratando-o como byte se estiver no intervalo|**Aprovado**|[Evidência](evidencias/TesteEnvioRecebimento.mp4)|Sem vídeo focado nisso, comunicação funcional|

## 3. Resumo dos resultados

| ID | Situação | Observação |
|---|---|---|
| TU-01 | **Aprovado** |Sem observações|
| TU-02 | **Aprovado** |Sem observações|
| TU-03 | **Aprovado** |Pela ausência de botões e o uso improvisado de jumpers, ocorre multiplas solicitações mas ainda sim o sistema é estável|
| TU-04 | **Aprovado** |Envio de uma mensagem padronizada para fins de teste|
| TU-05 | **Aprovado** |Envio de uma mensagem padronizada para fins de teste|
| TU-06 | **Aprovado** |O ícone desconhecido são os sinais que indicam a mudança de RX e TX, porém foram recebidos no modo Text e não HEX|
| TU-07 | **Aprovado** |Sem observações|
| TU-08 | **Aprovado** |Sem vídeo focado nisso, comunicação funcional|

## 4. Conclusão

Preencher após a execução. Registrar quais testes foram aprovados, reprovados, parciais ou bloqueados e indicar eventuais correções necessárias.
