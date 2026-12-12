# Software da Etapa 4

O firmware da Etapa 4 integra a interface touchscreen ao controle da PCI do gerador de funções. A versão final é o [projeto `function_generator_controller_lvgl_f756zg`](./function_generator_controller_lvgl_f756zg/), desenvolvido em C para a NUCLEO-F756ZG. Essa versão reúne a interface LVGL 9.5.0, o FreeRTOS, os seletores analógicos, o controle físico do offset e a geração da senoide por DMA. Os periféricos são configurados pelos registradores e cabeçalhos CMSIS. [1][2][3][4]

## Desenvolvimento

### Evolução a partir da Etapa 3

A [Etapa 3](../../etapa_3/software/README.md) terminou com o display operando na F439ZI, senoide e quadrada produzidas por interrupções do TIM6 e o valor de offset armazenado pela interface. A Etapa 4 acrescentou a atuação sobre os circuitos da PCI. Primeiro foram implementados os drivers dos multiplexadores e do offset e realizadas versões de teste por terminal nas placas F439ZI e F756ZG.

Em seguida, a interface foi portada para LVGL, mantendo os drivers do LCD e do touch e o fluxo de edição com **Salvar** e **Cancelar**. A lógica de controle dos ensaios seriais foi incorporada ao projeto com display na F756ZG. A senoide por DMA, inicialmente implementada na F439ZI, também foi portada para essa versão. A adaptação para o controlador LGDP4532 na F439ZI foi utilizada separadamente com o display reserva.

### Arquitetura do firmware

O ponto de entrada configura o clock interno HSI com PLL para 168 MHz nominais, inicializa os seletores da PCI e a USART3, cria as tarefas e inicia o escalonador. O barramento APB1 opera a 42 MHz e o TIM6 recebe clock de 84 MHz. A Tabela 1 apresenta a divisão das tarefas. [1][3][5]

A Figura 1 apresenta a partida, as chamadas feitas pelas tarefas e os periféricos responsáveis pela geração. As setas representam o fluxo de execução e configuração. As alterações são aplicadas no contexto da tarefa que chama signal_control. Depois da inicialização, SignalControl fica no ciclo de indicação pelo LD2.

<p align="center">
  <a href="../../images/Etapa04_FluxoTasks_Firmware.png">
    <img src="../../images/Etapa04_FluxoTasks_Firmware.png" alt="Fluxo das tarefas SignalControl, SerialControl e Interface e sua relação com signal_control, TIM6, DAC e DMA" width="650">
  </a>
</p>
<p align="center"><em>Figura 1 — Organização da execução do firmware. As prioridades são 5 para SignalControl, 4 para SerialControl e 1 para Interface.</em></p>

*Tabela 1 — Tarefas do firmware e prioridades relativas.*

| Tarefa | Prioridade | Responsabilidade |
|:--|:--:|:--|
| `SignalControl` | 5 | Inicializa a geração e alterna o LD2 a cada segundo para indicar execução |
| `SerialControl` | 4 | Interpreta os comandos de configuração e diagnóstico |
| Interface | 1 | Inicializa display, touch e LVGL e atende a interface |

Depois da inicialização, o hardware mantém a geração por DMA ou interrupções. As alterações solicitadas pela interface ou pela serial passam por `signal_control`, que mantém os parâmetros, valida os limites e utiliza um mutex para coordenar as chamadas aos drivers. A Tabela 2 relaciona cada parte do caminho de controle ao seu arquivo.

*Tabela 2 — Módulos que conectam a interface aos periféricos.*

| Arquivo | Papel na implementação |
|:--|:--|
| [Sources/main.c](./function_generator_controller_lvgl_f756zg/Sources/main.c) | Partida, criação das tarefas e tratamento de falhas |
| [UI/generator_ui.c](./function_generator_controller_lvgl_f756zg/UI/generator_ui.c) | Telas, controles gráficos e eventos de toque |
| [UI/generator_model.c](./function_generator_controller_lvgl_f756zg/UI/generator_model.c) | Parâmetro em edição, confirmação e cancelamento |
| [Port/lvgl_port.c](./function_generator_controller_lvgl_f756zg/Port/lvgl_port.c) | Conexão do LVGL aos drivers de display e touch |
| [Control/signal_control.c](./function_generator_controller_lvgl_f756zg/Control/signal_control.c) | Estado central, cálculo da amplitude e seleção das rotas analógicas |
| [Drivers/waveform_generator.c](./function_generator_controller_lvgl_f756zg/Drivers/waveform_generator.c) | DAC1, TIM6, DMA da senoide e sincronismo da serra |
| [BSP/signal_path_gpio.c](./function_generator_controller_lvgl_f756zg/BSP/signal_path_gpio.c) | Endereçamento dos multiplexadores da PCI |
| [Drivers/offset_control.c](./function_generator_controller_lvgl_f756zg/Drivers/offset_control.c) | Tensão em PA5 e polaridade em PA6 |

### Interface e porte do LVGL

O shield MCUFRIEND utiliza LCD RM68090 de 320 × 240 pixels, barramento paralelo de oito bits e touch resistivo. O LVGL desenha os controles em RGB565 e utiliza um buffer parcial de 24 linhas, com 15.360 bytes. A função `flush_display` envia a região renderizada ao LCD e libera o buffer após a transferência. O acesso ao barramento é realizado pelo processador. A Figura 2 apresenta a tela principal da versão final. [4][6]

> **Inserir imagem da Figura 2** — Tela principal do LVGL na NUCLEO-F756ZG, identificando a placa e o display utilizados.

*Figura 2 — Tela principal do gerador com seleção de onda e parâmetros de saída.*

A leitura do touch é consultada pelo LVGL a cada 10 ms. Os pinos compartilhados com o LCD são restaurados depois da leitura. Todas as chamadas do LVGL ficam na tarefa de interface, que executa seu tratador a cada 5 ms. Na adaptação para o Cortex-M7, o driver também passou a desbloquear o contador DWT e a conferir os pulsos de escrita pelo GPIO para preservar a temporização do LCD.

Ao tocar em um parâmetro, o modelo guarda um valor provisório. O controle deslizante e os botões **+** e **−** alteram esse valor. **Salvar** chama a função correspondente de `signal_control` e encerra a edição quando o pedido é aceito. **Cancelar** recupera o valor anterior. A escolha da forma de onda é aplicada imediatamente e o ciclo de trabalho só fica habilitado para a quadrada. A Figura 3 ilustra a edição.

> **Inserir imagem da Figura 3** — Edição de frequência, amplitude ou offset, com os controles Salvar e Cancelar visíveis.

*Figura 3 — Tela de edição de um parâmetro do gerador.*

### Geração dos sinais

O canal 1 do DAC1 fornece o sinal em PA4. O controle aceita frequência entre 1 Hz e 20 kHz, amplitude de 0 a 9,8 Vpp, offset entre −5 e +5 V e ciclo de trabalho de 0% a 100%. Esses intervalos são os limites de configuração do firmware. Os registros na saída final permitem caracterizar o desempenho da montagem em cada condição.

#### Senoide por DMA

O driver parte de uma tabela mestra de 250 amostras e seleciona 250, 125, 50, 25 ou 10 pontos por período, mantendo a taxa de atualização em até 200 kS/s. A amplitude é aplicada antes de iniciar a transferência. O TIM6 dispara o DAC e as requisições do conversor acionam o DMA1, Stream 5, canal 7, em modo circular. A Tabela 3 apresenta exemplos da relação entre a frequência e a quantidade de pontos. [5]

*Tabela 3 — Exemplos da configuração nominal da senoide.*

| Frequência | Pontos por período | Taxa de atualização | Intervalo entre amostras |
|:--|--:|--:|--:|
| 1 Hz | 250 | 250 S/s | 4 ms |
| 1 kHz | 125 | 125 kS/s | 8 µs |
| 5 kHz | 25 | 125 kS/s | 8 µs |
| 20 kHz | 10 | 200 kS/s | 5 µs |

A tabela de trabalho usa a seção `.dma_samples`. O linker a posiciona na SRAM a partir do endereço `0x20010000`. Na versão F756ZG, o cache de instruções é habilitado e o cache de dados permanece desabilitado. O driver acompanha erros de transferência e falta de amostras no DAC e interrompe a geração quando detecta essas falhas. O estado pode ser consultado pela serial.

#### Quadrada, triangular e dente de serra

Na quadrada, a interrupção do TIM6 alterna os níveis do DAC. O tempo em cada nível determina o ciclo de trabalho. Os valores de 0% e 100% mantêm a saída em nível constante. Para triangular e dente de serra, o DAC fornece uma quadrada com ciclo de trabalho fixo de 50% ao integrador analógico.

O firmware avalia 32 combinações formadas por oito resistores, de 5,6 kΩ a 47 kΩ, e quatro capacitores, de 1,8 nF a 3,3 µF. A escolha considera o polo do integrador, a excursão disponível no DAC, a amplitude solicitada e os fatores de correção da montagem. O cálculo implementado relaciona a amplitude do DAC à de saída por $V_{DAC,pp} = (V_{out,pp}/G) \cdot 4 f_{int} R_{ef} C \cdot k_C$, com ganho $G = 3,744$ e fator de correção $k_C$. Nessa relação, $f_{int}$ é a frequência aplicada ao integrador e $R_{ef}$ é a resistência selecionada acrescida da estimativa usada pelo firmware para a resistência da chave analógica.

Na serra, o firmware aplica ao integrador metade da frequência solicitada, com divisão inteira e mínimo de 1 Hz. O multiplexador combina os trechos das rampas para formar a saída. O PC8 comanda a entrada de seleção do U10 em sincronismo com as transições da quadrada. Essa configuração corresponde à revisão da PCI com Q1 removido e PC8 ligado ao pino 11 de U10 por R18. A Tabela 4 reúne os pinos dos sinais e seletores, definidos em [BSP/board.h](./function_generator_controller_lvgl_f756zg/BSP/board.h).

*Tabela 4 — Pinos utilizados no controle da PCI e no diagnóstico.*

| Função | Pinos |
|:--|:--|
| Sinal do DAC1, canal 1, e leitura pelo ADC2 | PA4 |
| Tensão do offset pelo DAC1, canal 2 | PA5 |
| Polaridade do offset | PA6 |
| Endereço dos resistores, A/B/C | PF4, PB6, PB2 |
| Endereço dos capacitores, A/B | PD11, PE2 |
| Seleção da saída, B/C | PD7, PG3 |
| Sincronismo da serra no U10 | PC8 |
| USART3, TX/RX | PD8, PD9 |

### Offset e calibração

O canal 2 do DAC1 fornece em PA5 a tensão contínua de controle. PA6 seleciona a polaridade do estágio diferencial. O cálculo utiliza a relação nominal $V_{offset} = 1,5 \cdot (V_{PA6} - V_{PA5})$, mantendo PA5 entre 0 e 3,3 V. O intervalo nominal desse estágio é próximo de ±4,95 V. O firmware aceita pedidos de ±5 V e limita a tensão calculada ao intervalo do DAC.

O ganho efetivo do amplificador foi ajustado para 3,744 vezes. O arquivo [signal_control_config.h](./function_generator_controller_lvgl_f756zg/Control/signal_control_config.h) também registra os fatores do integrador. A Tabela 5 reúne as medições anotadas durante a calibração e os fatores incorporados ao código. Os valores medidos correspondem às condições anteriores à aplicação do respectivo refinamento.

*Tabela 5 — Registros usados no ajuste das faixas do integrador, com 2,5 Vpp solicitados.*

| Capacitor | Condição registrada | Fator final no código |
|:--|:--|--:|
| C14, 3,3 µF | Fator adotado da faixa vizinha C15 | 0,3430 |
| C15, 270 nF | 2,82 Vpp a 100 Hz antes do refinamento | 0,3430 |
| C17, 22 nF | 2,92 Vpp a 1 kHz antes do refinamento | 0,3312 |
| C18, 1,8 nF | 2,50 Vpp a 5 kHz | 0,3869 |

### Diagnóstico e partida

A USART3 utiliza PD8 e PD9 a 115200 bit/s, com oito bits de dados, sem paridade e um stop bit. O terminal permite consultar `status` ou `get`, executar `selftest`, listar os comandos por `help` e configurar onda, frequência, amplitude, offset e ciclo de trabalho. Há também comandos manuais dos seletores, utilizados no diagnóstico da PCI.

O autoteste usa o ADC2, canal 4, para medir o nó de PA4. O procedimento registra mínimo, máximo e média, calcula a amplitude pico a pico e estima a frequência por cruzamentos do sinal. A avaliação usa tolerância de 20% mais 30 mV para amplitude e de 5% mais 2 Hz para frequência. Para triangular e serra, o sinal observado em PA4 é a quadrada que alimenta o circuito analógico.

Na investigação da partida sem USB, o firmware recebeu uma espera inicial de 500 ms antes da inicialização do LCD e mensagens seriais para acompanhar a sequência de partida. O LD2 alterna a cada segundo após a inicialização do controle. O tratamento de falhas acende o LD3 e informa a causa pela serial, incluindo dados de HardFault quando disponíveis. A confirmação da partida com alimentação pela PCI deve acompanhar os registros finais de bancada.

## Testes

Os ensaios do projeto utilizaram o osciloscópio na saída final, o autoteste em PA4 e a serial para conferir os parâmetros. A Figura 4 fica reservada aos registros da saída após a integração. Cada captura deve identificar a forma de onda, os valores configurados, a placa utilizada, o ponto de medição e os valores medidos.

> **Inserir imagens da Figura 4** — Capturas da senoide, quadrada, triangular e dente de serra na saída final e comparação de offsets negativo, nulo e positivo.

*Figura 4 — Formas de onda e ajustes de offset medidos após os circuitos analógicos.*

A Tabela 6 organiza os registros que completarão a documentação dos testes. O [roteiro de bancada](./function_generator_controller_lvgl_f756zg/teste_saidas_f756zg.txt) contém as configurações sugeridas e os campos de medição.

*Tabela 6 — Registros a acrescentar aos testes de integração.*

| Verificação | Registro a acrescentar |
|:--|:--|
| Navegação e confirmação de parâmetros | Fotos das telas e observação de Salvar e Cancelar |
| Senoide por DMA | Frequência, amplitude configurada e medida e estado informado pela serial |
| Quadrada e ciclo de trabalho | Amplitude, frequência e ciclo medidos |
| Triangular e serra | Amplitude e frequência medidas, faixa RC selecionada e condição das rampas |
| Offset físico | Tensão média na saída para cada ajuste e amplitude do sinal |
| Autoteste interno | Valores medidos em PA4 e resultado enviado pela serial |
| Partida sem USB | Alimentação utilizada, indicação do LD2 e funcionamento da interface |

### Compilação do projeto final

O projeto contém os arquivos do STM32CubeIDE, o código CMSIS e o FreeRTOS necessários à compilação. O LVGL é obtido pelo CMake em uma revisão fixa, com verificação SHA-256, e armazenado em `.cache`. O compilador deve disponibilizar o GCC para ARM no PATH, junto do Ninja. O CMake mínimo é 3.24.

No STM32CubeIDE, importe a pasta como projeto existente, confira o diretório de origem e selecione **Build Project** na configuração **Release**. Pelo terminal, dentro da pasta do projeto, configure com `cmake --preset Release` e compile com `cmake --build --preset Release`. O projeto aplica `-Wall -Werror` ao código da aplicação e gera o arquivo ELF e o mapa de memória em Release.

A recompilação Release de 12/12/2026 concluiu sem erros ou avisos, com ocupação de 234.656 bytes de flash e 132.256 bytes de RAM informada pelo linker. O mapa posicionou a tabela de amostras em 0x200200B4, na SRAM. Essa verificação foi feita durante a organização da entrega.

## Referências (links/datasheets/livros)

1. [STMicroelectronics — STM32F756ZG](https://www.st.com/en/microcontrollers-microprocessors/stm32f756zg.html)
2. [Arm — CMSIS](https://arm-software.github.io/CMSIS_6/latest/General/index.html)
3. [FreeRTOS — Documentação do kernel](https://www.freertos.org/Documentation/02-Kernel/01-About-the-FreeRTOS-kernel/01-About-the-FreeRTOS-Kernel)
4. [LVGL — Documentação oficial](https://docs.lvgl.io/)
5. [STMicroelectronics — Manual de referência RM0385](https://www.st.com/resource/en/reference_manual/dm00124865.pdf)
6. [Raydium — Datasheet do controlador RM68090](https://www.crystalfontz.com/controllers/uploaded/Raydium_RM68090_v0.4.pdf)


