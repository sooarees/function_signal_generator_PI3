# Etapa 4

Nesta etapa, o firmware e a interface touchscreen foram integrados à placa de circuito impresso (PCI) do gerador. O desenvolvimento partiu da versão da Etapa 3 e avançou para o controle dos multiplexadores, a aplicação elétrica do offset, a calibração da amplitude e a geração da senoide por DMA. A versão final utiliza a NUCLEO-F756ZG com interface LVGL. O conjunto foi utilizado nos testes de bancada e na apresentação do projeto.

<!-- Contribuicao de firmware e interface. Complementar com as partes dos demais integrantes e revisar o limite de 600 a 1000 palavras para o arquivo completo. -->

## Desenvolver versão final de PCI

<!-- Parte a complementar pelos responsáveis pelo projeto e fabricação da PCI. -->

## Desenvolver versão final da interface

### Integração do firmware

Na Etapa 3, o display já permitia configurar o gerador na NUCLEO-F439ZI. A integração com a PCI exigiu acrescentar o controle dos seletores analógicos e do estágio de offset. Inicialmente, esses recursos foram testados por comandos seriais na F439ZI e, depois, na F756ZG. A versão com display reuniu esse controle à interface gráfica. O acesso aos periféricos utiliza os cabeçalhos CMSIS e os registradores do STM32. [1][2]

A Figura 1 mostra como o código executa desde a partida. O FreeRTOS escalona três tarefas. SignalControl inicializa o gerador e depois alterna o LD2 a cada segundo. Interface atende o LVGL e o toque, enquanto SerialControl recebe os comandos do terminal. As duas chamam a camada signal_control para ajustar os parâmetros, com acesso coordenado por mutex. O DMA e as interrupções do TIM6 mantêm a geração durante as esperas das tarefas. Os módulos e suas responsabilidades estão na [documentação de software](./software/README.md#arquitetura-do-firmware). [3]

<p align="center">
  <a href="../images/Etapa04_FluxoTasks_Firmware.png">
    <img src="../images/Etapa04_FluxoTasks_Firmware.png" alt="Fluxo de execução desde main e o escalonador do FreeRTOS, com as três tarefas, o controle compartilhado e a geração por DMA ou interrupções" width="650">
  </a>
</p>
<p align="center"><em>Figura 1 — Fluxo de execução do firmware final na NUCLEO-F756ZG. A linha tracejada indica a inicialização realizada uma vez por SignalControl.</em></p>

O firmware também passou a selecionar automaticamente uma das 32 combinações de oito resistores e quatro capacitores do integrador. O cálculo considera a frequência e a amplitude solicitadas. Para o offset, o segundo canal do DAC, em PA5, fornece a tensão contínua, enquanto PA6 seleciona a polaridade aplicada ao estágio analógico.

### Interface touchscreen

A interface foi portada para o LVGL 9.5.0, reaproveitando os drivers do LCD RM68090 e do touch resistivo. A tela principal reúne as quatro formas de onda e os ajustes de frequência, amplitude, offset e ciclo de trabalho. A seleção da onda é imediata. Na edição de um parâmetro, **Salvar** aplica o valor e **Cancelar** preserva o anterior. O ajuste do ciclo de trabalho fica disponível para a onda quadrada. A Figura 2 apresenta os dois estados da interface. [4]

> **Inserir imagem da Figura 2** — Tela principal e tela de edição de um parâmetro na versão final.

*Figura 2 — Interface touchscreen do gerador e fluxo de edição com Salvar e Cancelar.*

### Geração e calibração dos sinais

Na senoide, o TIM6 dispara o DAC e o DMA circular transfere as amostras da memória para o conversor. Assim, o processador deixa de atender uma interrupção para cada ponto da onda. A quadrada continua utilizando interrupções do TIM6 para alternar os dois níveis do DAC. Para triangular e dente de serra, o firmware fornece uma quadrada ao integrador e configura a rota analógica correspondente. O sincronismo da serra foi adaptado à revisão da PCI em que PC8 comanda o multiplexador U10.

O ganho de saída adotado no controle foi ajustado para 3,744 vezes a partir dos ensaios de bancada. Também foram incorporados fatores de correção por faixa do integrador. Os cálculos, a pinagem e os registros usados nesses ajustes estão na [descrição da geração e da calibração](./software/README.md#geração-dos-sinais).

## Desenvolver versão final de case

<!-- Parte a complementar pelos responsáveis pelo gabinete e pela montagem mecânica. -->

## Validar funcionamento do produto

Os ensaios de integração utilizaram o osciloscópio na saída final, o terminal serial para conferir os parâmetros e o autoteste interno pelo ADC2 em PA4. A medição em PA4 acompanha o sinal do DAC, enquanto a saída final inclui os efeitos dos circuitos analógicos e do offset. A Figura 3 reúne os registros das formas de onda e dos ajustes de offset.

> **Inserir imagens da Figura 3** — Capturas das quatro formas de onda e dos testes de offset, com os valores configurados e medidos.

*Figura 3 — Registros de bancada da saída final do gerador.*

A compilação Release foi utilizada para verificar a integração do firmware. O diagnóstico de partida incluiu mensagens seriais e a indicação de execução pelo LED LD2. Os procedimentos de teste e os campos para completar as medições estão na [seção de testes do software](./software/README.md#testes).

<!-- Acrescentar os testes dos demais subsistemas e revisar as chamadas das figuras apos inserir as imagens. -->

## Referências (links/datasheets/livros)

1. [STMicroelectronics — STM32F756ZG](https://www.st.com/en/microcontrollers-microprocessors/stm32f756zg.html)
2. [Arm — CMSIS](https://arm-software.github.io/CMSIS_6/latest/General/index.html)
3. [FreeRTOS — Documentação do kernel](https://www.freertos.org/Documentation/02-Kernel/01-About-the-FreeRTOS-kernel/01-About-the-FreeRTOS-Kernel)
4. [LVGL — Documentação oficial](https://docs.lvgl.io/)


