# Hardware da Etapa 4

Nesta etapa, os circuitos analógicos que na Etapa 3 foram ensaiados separadamente passaram para uma única placa de circuito impresso (PCI). A placa foi desenhada no KiCad [9], fabricada, montada e instalada no gabinete junto com a NUCLEO-F756ZG e o display. Os ensaios de bancada com a placa montada mostraram problemas que levaram a trocas de componentes e a pequenos retrabalhos, também registrados neste documento.

## Desenvolvimento

### Alterações em relação à Etapa 3

A arquitetura de geração foi mantida. O DAC produz a senoide e a onda quadrada, e a quadrada alimenta um integrador que gera a triangular e, com o auxílio de um multiplexador, o dente de serra. As mudanças ficaram na seleção das faixas do integrador, na alimentação e no acoplamento entre os estágios, como resume a Tabela 1.

*Tabela 1 — Principais alterações do hardware entre as Etapas 3 e 4.*

| Item | Etapa 3 | Etapa 4 |
|:--|:--|:--|
| Microcontrolador | NUCLEO-F439ZI | NUCLEO-F756ZG encaixada na PCI |
| Faixas do integrador | Dois integradores com capacitor fixo e quatro CD4051B para 32 resistores | Um integrador com dois CD4051B em sequência, 8 resistores e 4 capacitores |
| Fonte de −12 V | XL6019, incompatível com o terra comum | HLK-PM12 com a saída invertida |
| Acoplamento do sinal | 82 nF na entrada do amplificador, com corte em 42 Hz | 10 µF e 1 MΩ em cada entrada do U10, com corte em 0,016 Hz |
| Montagem | Blocos separados em protoboard | PCI de dupla face com 150 × 100 mm |

A principal mudança foi no integrador. A proposta de usar multiplexadores CD4051B [1] continuou, mas eles foram organizados em sequência no caminho do sinal. O U8 escolhe um dos oito resistores de entrada e o U6 escolhe um dos quatro capacitores de realimentação. Como a inclinação da rampa depende do produto RC, os dois CIs juntos oferecem as 32 combinações previstas na Etapa 3, agora com um único integrador e 8 resistores no lugar de 32.

### Arquitetura da placa

O esquemático foi dividido nas folhas `Supply`, `MCU`, `SineFilter`, `TriangularSawtooth`, `Mux` e `Offset_Amplifier`, e o projeto completo pode ser aberto por [`WaveFormGenerator.kicad_pro`](./WaveFormGenerator/WaveFormGenerator.kicad_pro). A Figura 1 mostra o caminho do sinal na placa.

<p align="center">
  <a href="../../images/Etapa04_PCI_DiagramaDeBlocos.png">
    <img src="../../images/Etapa04_PCI_DiagramaDeBlocos.png" alt="Diagrama de blocos da PCI, do DAC da NUCLEO até os bornes de saída" width="760">
  </a>
</p>
<p align="center"><em>Figura 1 — Diagrama de blocos da PCI. O integrador, o filtro e o próprio DAC alimentam o U10, que escolhe a forma de onda.</em></p>

O sinal do DAC sai pelo PA4 e segue três caminhos. No primeiro, o filtro senoidal da Etapa 3, mantido com os mesmos valores, suaviza os degraus da senoide. No segundo, a quadrada entra no integrador ativo U7A [2][10], cuja entrada não inversora recebe cerca de 1,5 V de um divisor do +5 V. Um resistor de 1 MΩ em paralelo com o capacitor evita que a saída derive até a saturação, e o U7B inverte a triangular. No terceiro caminho, a quadrada vai direto ao multiplexador de saída.

O U10 recebe a triangular invertida em X0, a triangular em X1 e X2, a senoide em X4 e a quadrada em X6. Cada entrada passa por um capacitor de 10 µF, com 1 MΩ para o GND, que retira o nível contínuo do caminho. No dente de serra, a entrada A do U10 alterna entre X0 e X1 a cada meio período, e a saída junta os trechos de subida das duas triangulares. Depois do U10, o buffer U9D entrega o sinal ao estágio de saída.

O estágio de offset e amplificação manteve os valores da Etapa 3 [2][3]. O U11 gera o offset a partir de PA5 e PA6, com ganho diferencial de 1,5, e o U12 soma esse offset ao sinal com ganho teórico de 3,6. A diferença é que o capacitor de 82 nF em série com a entrada foi eliminado, pois o acoplamento passou para as entradas do U10.

Os três CD4051B são alimentados com 3,3 V em VDD e −12 V em VEE. Desse modo, os endereços são comandados diretamente pelos GPIOs do STM32 e os sinais negativos passam pelas chaves [1]. A pinagem usada pelo firmware está na [documentação de software](../software/README.md#quadrada-triangular-e-dente-de-serra).

### Alimentação

A placa é ligada diretamente à rede de 220 V. Na entrada há um varistor e dois capacitores de 100 nF, enquanto a chave e o fusível ficam no painel do gabinete. O HLK-PM01 fornece +5 V à placa e à NUCLEO [6], e o módulo MT3608 eleva esse valor para +12 V [8]. O −12 V, que na Etapa 3 seria obtido com o XL6019, passou a vir de um HLK-PM12 [7]. Como a saída desse módulo é isolada da rede, o terminal positivo foi ligado ao GND e o negativo passou a fornecer −12 V. Os 3,3 V dos multiplexadores vêm do regulador da NUCLEO.

Sem o cabo USB, a NUCLEO ficava presa em reset. Com o JP3 aberto, o +5 V da PCI não chegava à parte do ST-LINK, que mantinha o pino NRST em nível baixo. Um fio entre o +5 V e o pino E5V (CN11, pino 6) passou a alimentar o ST-LINK, e o gerador começou a ligar apenas pela rede [5].

### Layout e fabricação

A PCI tem 150 × 100 mm e duas camadas, com plano de GND nas duas faces, como mostra a Figura 2. As trilhas de sinal têm 1 mm, e as de alimentação e da rede chegam a 2 mm. A entrada de 220 V e os módulos HLK ficaram agrupados em uma região separada, longe dos circuitos de sinal. A NUCLEO-F756ZG é encaixada diretamente na PCI, e o símbolo e o footprint da NUCLEO-F439ZI foram mantidos, pois as duas placas seguem o mesmo padrão Nucleo-144 [5].

<p align="center">
  <a href="../../images/Etapa04_PCI_Layout.png">
    <img src="../../images/Etapa04_PCI_Layout.png" alt="Layout das duas camadas da PCI no KiCad" width="560">
  </a>
</p>
<p align="center"><em>Figura 2 — Layout da PCI no KiCad, com a camada superior em vermelho e a inferior em azul.</em></p>

Os resistores e a maior parte dos capacitores SMD ficam na face inferior, enquanto os CIs, os módulos de fonte e os conectores ficam na face superior. A Figura 3 mostra as duas faces no modelo 3D.

<p align="center"><img src="../../images/Etapa04_PCI_Render3DSuperior.png" alt="Face superior da PCI no modelo 3D" width="380"> <img src="../../images/Etapa04_PCI_Render3DInferior.png" alt="Face inferior da PCI no modelo 3D, com os componentes SMD" width="360"></p>
<p align="center"><em>Figura 3 — Modelo 3D da PCI. Face superior à esquerda e face inferior à direita.</em></p>

A placa fabricada aparece na Figura 4. Os CIs foram montados em soquetes, o que permitiu trocar o U10 durante os testes sem dessoldar componentes. O conjunto é fixado ao gabinete por quatro furos M3, como mostra a Figura 5. A rede chega à placa por fios vindos do painel lateral, onde ficam o conector IEC, a chave e o fusível, e a saída do gerador é ligada aos bornes do painel frontal (Figura 6). O projeto mecânico está descrito na [seção do gabinete](../README.md#desenvolver-versão-final-de-case).

<p align="center">
  <img src="../../images/Etapa04_PCI_Fabricada.jpeg" alt="PCI fabricada, com soquetes, conectores da NUCLEO e módulos de fonte" width="480">
</p>
<p align="center"><em>Figura 4 — PCI fabricada, antes da instalação da NUCLEO.</em></p>

<p align="center">
  <img src="../../images/Etapa04_Gabinete_MontagemInterna.jpeg" alt="PCI, NUCLEO-F756ZG e display instalados no gabinete aberto" width="420">
</p>
<p align="center"><em>Figura 5 — PCI, NUCLEO-F756ZG e display instalados no gabinete.</em></p>

<p align="center"><img src="../../images/Etapa04_Gabinete_PainelFrontal.jpeg" alt="Gabinete fechado visto pela frente, com o display e os bornes de saída" width="360"> <img src="../../images/Etapa04_Gabinete_PainelEnergia.jpeg" alt="Painel lateral com o conector IEC, a chave liga/desliga e o porta-fusível" width="360"></p>
<p align="center"><em>Figura 6 — Gabinete fechado. Bornes de saída no painel frontal, à esquerda, e entrada de rede no painel lateral, à direita.</em></p>

### Correções após os ensaios

Os primeiros ensaios da placa montada levaram às alterações da Tabela 2. As três mais importantes estão explicadas a seguir.

*Tabela 2 — Alterações feitas na placa depois dos ensaios.*

| Alteração | Motivo |
|:--|:--|
| Novos valores nos resistores e capacitores do integrador | Resistência vista pelo DAC abaixo do mínimo especificado |
| C25, C26, C28 e C29 trocados por 10 µF | Peças 0402 com capacitância menor que a do projeto |
| Q1 retirado, com o PC8 comandando o pino A do U10 pelo R18 | Dente de serra preso na triangular invertida |
| R20 retirado | Comparador U9A sem função depois da retirada do Q1 |
| U10 substituído | Entrada A do CI anterior respondendo com atraso |
| Capacitor de 10 µF na junção de R7 e R15 | Filtragem da referência do integrador |
| Fio do +5 V ao E5V da NUCLEO | Partida sem o cabo USB |

A entrada inversora do integrador fica em cerca de 1,5 V, e o DAC enxerga o resistor escolhido pelo U8 como carga. Com os valores originais, de 270 Ω a 2,7 kΩ, a corrente chegava a cerca de 3,5 mA, enquanto o buffer do DAC é especificado para cargas a partir de 5 kΩ [4]. Como o U8 está sempre habilitado, essa carga existia em todas as formas de onda. Os resistores foram trocados por valores de 5,6 kΩ a 47 kΩ, e os capacitores foram reduzidos em proporção semelhante, para manter a faixa de frequências. A Tabela 3 compara os valores. Os arquivos do KiCad ainda mostram os valores do projeto original.

*Tabela 3 — Componentes do integrador no projeto e na placa montada.*

| Componente | Entrada do multiplexador | Projeto | Montado |
|:--|:-:|--:|--:|
| R8 | U8, X0 | 2,7 kΩ | 47 kΩ |
| R9 | U8, X1 | 1,8 kΩ | 33 kΩ |
| R10 | U8, X2 | 1,5 kΩ | 27 kΩ |
| R12 | U8, X3 | 1 kΩ | 18 kΩ |
| R13 | U8, X4 | 820 Ω | 15 kΩ |
| R14 | U8, X5 | 560 Ω | 10 kΩ |
| R16 | U8, X6 | 390 Ω | 8,2 kΩ |
| R17 | U8, X7 | 270 Ω | 5,6 kΩ |
| C14 | U6, X0 | 47 µF | 3,3 µF |
| C15 | U6, X1 | 3,9 µF | 270 nF |
| C17 | U6, X2 | 330 nF | 22 nF |
| C18 | U6, X3 | 27 nF | 1,8 nF |

Os capacitores de acoplamento C25, C26, C28 e C29 foram montados com peças 0402, de capacitância bem menor que os 10 µF do projeto, e as entradas do U10 passaram a se comportar como um filtro passa-altas. A Figura 7 mostra o efeito em uma senoide de 10 Hz: o sinal está limpo no PA4, mas chega à saída apenas como picos. Com capacitores de 10 µF, a triangular de 10 Hz deixou de sair curvada e a quadrada ficou mais plana.

<p align="center">
  <img src="../../images/Etapa04_Teste_Senoide10Hz.jpeg" alt="Senoide de 10 Hz no PA4 em verde e saída distorcida em amarelo" width="440">
</p>
<p align="center"><em>Figura 7 — Senoide de 10 Hz antes da troca dos capacitores de acoplamento. Verde: PA4. Amarelo: saída do gerador.</em></p>

No dente de serra, o projeto previa que o comparador U9A comparasse a quadrada do DAC com 1,5 V e acionasse o Q1, que comandava a entrada A do U10 junto com o R18. Na placa, o pino A recebia picos de até 3,68 V, acima dos 3,3 V de alimentação do CI, e a saída ficava presa na triangular invertida. Um filtro nesse pino e um diodo no gate do Q1 não resolveram. A alternativa adotada foi retirar o Q1 e deixar o PC8 comandar o pino A pelo R18. O firmware passou a alternar o PC8 junto com as transições da quadrada, e o integrador recebe metade da frequência pedida, já que cada período da triangular forma dois dentes.

Sem o Q1, o comparador U9A ficou sem função, mas continuava chaveando ±12 V dentro do mesmo TL084 do buffer de saída. Por isso, o R20 foi retirado. A Figura 8 mostra o dente de serra de 100 Hz depois da troca dos capacitores de acoplamento, ainda antes da troca do U10. Nessa condição, a troca de entrada falhava em parte das bordas em 1 kHz, e o CI foi substituído.

<p align="center">
  <img src="../../images/Etapa04_Teste_DenteDeSerra100Hz.jpeg" alt="Dente de serra de 100 Hz no osciloscópio" width="440">
</p>
<p align="center"><em>Figura 8 — Dente de serra pedido em 100 Hz, depois da troca dos capacitores de acoplamento.</em></p>

## Testes

O primeiro ensaio completo da placa foi feito com o osciloscópio na saída, sem carga, já com os novos valores do integrador, mas antes da troca dos capacitores de acoplamento e do U10. A Tabela 4 resume os resultados.

*Tabela 4 — Primeiro ensaio completo da PCI montada.*

| Forma de onda | Ajuste | Medido | Observação |
|:--|:--|:--|:--|
| Senoide | 1 kHz, 2,5 Vpp | 2,50 Vpp e 1,02 kHz | Forma correta |
| Senoide | 1 kHz, 9,8 Vpp | 9,44 Vpp | Sem corte nos picos |
| Senoide | 20 kHz, 2,5 Vpp | 2,24 Vpp | Amplitude menor que a pedida |
| Triangular | 10 Hz, 2,5 Vpp | 2,24 Vpp | Rampas bastante curvadas |
| Triangular | 100 Hz, 2,5 Vpp | 2,72 Vpp | Rampas levemente curvadas |
| Triangular | 1 kHz, 1 e 8 Vpp | 1,07 e 7,84 Vpp | Forma correta |
| Triangular | 5 e 20 kHz, 2,5 Vpp | 2,52 Vpp | Forma correta, mas instável |
| Dente de serra | 100 Hz, 2,5 Vpp | 2,32 Vpp | Subida curvada |
| Dente de serra | 1 kHz, 2,5 Vpp | 2,48 Vpp | Saiu uma triangular de 510 Hz |
| Quadrada | 1 kHz, 10, 50 e 90% | 10,2, 51 e 89,8% | Topo levemente inclinado |
| Offset | −5, 0 e +5 V | −4,84 V, −10 mV e +4,95 V | Senoide de 1 Vpp |

A senoide, a quadrada e o offset ficaram próximos dos valores pedidos. O offset ficou dentro da faixa teórica de ±4,95 V do estágio diferencial. Em 20 kHz, a senoide caiu cerca de 10%, o que se atribui à atenuação do filtro e ao pequeno número de pontos por período nessa frequência. As rampas curvadas em baixa frequência e o topo inclinado da quadrada vinham dos capacitores de acoplamento, e a falha do dente de serra em 1 kHz foi atribuída à entrada A do U10.

Na placa, o ganho medido do estágio de saída foi 3,744, contra 3,6 teóricos e 3,15 na protoboard da Etapa 3. A amplitude da triangular saiu cerca de 2,6 vezes maior que a prevista pela fórmula ideal do integrador, e a causa dessa diferença não foi isolada até a entrega. O firmware compensa esse desvio com um fator por capacitor, obtido nos ensaios e descrito na [documentação de software](../software/README.md#offset-e-calibração).

Dois pontos ficaram em aberto. O primeiro é a variação do nível contínuo da triangular em frequências mais altas, como 5 e 20 kHz. A referência do integrador vem de um divisor do +5 V, enquanto o centro da quadrada depende do 3,3 V da NUCLEO. A diferença entre os dois é amplificada pela razão entre o resistor de 1 MΩ e o resistor escolhido, que chega a cerca de 180 com 5,6 kΩ. O capacitor de 10 µF acrescentado na referência não resolveu a variação. Em uma nova revisão, a referência deve ser derivada do mesmo 3,3 V usado pelo DAC. O segundo é o ruído de alta frequência presente nas formas de onda, provavelmente ligado às fontes chaveadas da placa.

## Referências

1. [Texas Instruments — CD4051B CMOS Analog Multiplexer/Demultiplexer](https://www.ti.com/lit/ds/symlink/cd4051b.pdf)
2. [Texas Instruments — TL084 JFET-Input Operational Amplifier](https://www.ti.com/lit/ds/symlink/tl084.pdf)
3. [Texas Instruments — TL081 JFET-Input Operational Amplifier](https://www.ti.com/lit/ds/symlink/tl081.pdf)
4. [STMicroelectronics — Datasheet STM32F756xx (DS10915)](https://www.st.com/resource/en/datasheet/stm32f756zg.pdf)
5. [STMicroelectronics — UM1974: STM32 Nucleo-144 boards (MB1137)](https://www.st.com/resource/en/user_manual/um1974-stm32-nucleo144-boards-mb1137-stmicroelectronics.pdf)
6. [Hi-Link — Datasheet HLK-PM01](https://www.lcsc.com/datasheet/C209903.pdf)
7. [Hi-Link — Datasheet HLK-PM12](https://www.lcsc.com/datasheet/C209905.pdf)
8. [Aerosemi — MT3608, conversor elevador de 2 A](https://www.lcsc.com/product-detail/C84817.html)
9. [KiCad — documentação oficial](https://docs.kicad.org/)
10. SEDRA, Adel S.; SMITH, Kenneth C. *Microeletrônica*. 7. ed. São Paulo: Pearson Education do Brasil, 2017.
