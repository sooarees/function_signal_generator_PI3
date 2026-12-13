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

### Visão geral

Esta seção descreve o gabinete (case) desenvolvido para a placa do WaveForm Generator, um gerador de funções de bancada, com o objetivo de convertê-la em um instrumento fechado para uso em laboratório. O gabinete é composto por duas peças fabricadas por manufatura aditiva (FDM), base e tampa, com dimensões externas de 186,7 × 182,3 × 40,3 mm.

O referencial geométrico do projeto é o display, posicionado no centro da tampa. A saída de sinal está no painel frontal, a entrada de alimentação CA em um painel lateral, e a dissipação térmica é feita por convecção natural, sem ventilação forçada.

<p align="center">
  <a href="../images/01_perspectiva_frontal.png">
    <img src="../images/01_perspectiva_frontal.png" alt="Gabinete montado, perspectiva frontal" width="650">
  </a>
</p>
<p align="center"><em>Figura 1 — Gabinete montado, perspectiva frontal.</em></p>

### Requisitos de projeto

O dimensionamento atendeu aos seguintes requisitos:

- Display centralizado na tampa, com a janela coincidente com a área ativa da tela.
- Saída de sinal por bornes de painel, compatíveis com plugues banana de 4 mm.
- Entrada de rede por conector IEC 60320 C14, com interruptor liga/desliga e fusível acessíveis externamente.
- Segregação física entre o circuito de rede e o circuito de sinal.
- Dissipação térmica passiva compatível com as fontes chaveadas internas.
- Fixações desmontáveis, com roscas metálicas resistentes a ciclos repetidos de montagem.
- Fabricação em impressora FDM convencional, sem material de suporte nas superfícies funcionais.
- Identificação do equipamento e da instituição (IFSC) integrada à peça.

### Arquitetura e dimensões

O gabinete é bipartido, com acoplamento entre base e tampa por um ressalto de encaixe (lábio) interno à tampa. A base concentra a placa e todos os componentes de painel; a tampa incorpora a janela do display e as colunas de fixação (Figura 2).

<p align="center">
  <a href="../images/06_vista_explodida.png">
    <img src="../images/06_vista_explodida.png" alt="Vista explodida: base, placa e tampa" width="650">
  </a>
</p>
<p align="center"><em>Figura 2 — Vista explodida: base, placa e tampa.</em></p>

| Item | Valor |
| --- | --- |
| Dimensões externas | 186,7 × 182,3 × 40,3 mm |
| Janela do display | 37,72 × 49,96 mm |
| Sobreposição da janela sobre a área ativa | 0,5 mm por lado |
| Raio de concordância das arestas superiores | 1,5 mm |
| Chanfro da aresta inferior | 2,5 mm |
| Folga lateral entre placa e paredes | 1,5 mm |

A Figura 3 apresenta a janela do display centralizada na tampa.

<p align="center">
  <a href="../images/05_vista_superior.png">
    <img src="../images/05_vista_superior.png" alt="Vista superior, com o display centralizado" width="650">
  </a>
</p>
<p align="center"><em>Figura 3 — Vista superior, com o display centralizado.</em></p>

### Interfaces

O painel frontal contém exclusivamente a saída de sinal (Figura 4). Os componentes do circuito de rede estão agrupados em um painel lateral, afastados da região de operação e medição (Figura 5).

| Painel | Componente |
| --- | --- |
| Frontal (OUTPUT) | 2 bornes de painel com haste M3 |
| Lateral (AC IN) | Conector IEC C14 Bulgin PX0580/28 |
| Lateral (AC IN) | Chave gangorra (rocker) snap-in |
| Lateral (AC IN) | Porta-fusível de painel 7/16" |

<p align="center">
  <a href="../images/04_frente_OUTPUT.png">
    <img src="../images/04_frente_OUTPUT.png" alt="Painel frontal com a saída de sinal (OUTPUT)" width="650">
  </a>
</p>
<p align="center"><em>Figura 4 — Painel frontal com a saída de sinal (OUTPUT).</em></p>

Os componentes de alimentação estão posicionados na região inferior do painel lateral, com a identificação AC IN gravada acima do conector.

<p align="center">
  <a href="../images/03_painel_de_energia_AC_IN.png">
    <img src="../images/03_painel_de_energia_AC_IN.png" alt="Painel lateral de energia (AC IN)" width="650">
  </a>
</p>
<p align="center"><em>Figura 5 — Painel lateral de energia (AC IN): conector IEC, chave e porta-fusível.</em></p>

### Fixação da placa e montagem

Todas as uniões roscadas utilizam insertos de latão M3 instalados por termoinserção, evitando rosca direta no polímero. Isso preserva a integridade da rosca ao longo de sucessivos ciclos de montagem e desmontagem para manutenção.

- **Placa:** fixada sobre 4 espaçadores (standoffs) integrados ao fundo da base, cada um com inserto M3 (Figura 6). Os furos-guia têm 1,2 mm de profundidade adicional em relação ao comprimento do inserto, para alojar o material fundido deslocado durante a termoinserção.
- **Tampa:** o lábio interno garante o alinhamento e o posicionamento relativo entre as peças. O lábio possui um alívio na região da extremidade da placa Nucleo, para evitar interferência (Figura 7).
- **Fechamento:** 4 parafusos M3 inseridos pela face inferior da base, roscados em insertos na extremidade das colunas da tampa (Figura 8). Os furos possuem rebaixo (counterbore) de Ø6,5 × 3,5 mm, compatível com cabeça cilíndrica sextavado interno (DIN 912), panela ou cilíndrica com fenda.

Com parafuso M3×8, o comprimento de engajamento no inserto é de aproximadamente 4,2 mm (≈ 1,4 × o diâmetro nominal), suficiente para a aplicação. Recomenda-se M3×10, que aproveita uma parcela maior do comprimento útil do inserto.

<p align="center">
  <a href="../images/10_base_fixacao_da_placa.png">
    <img src="../images/10_base_fixacao_da_placa.png" alt="Base sem a placa, com os 4 espaçadores e insertos" width="650">
  </a>
</p>
<p align="center"><em>Figura 6 — Base sem a placa, com os 4 espaçadores e insertos.</em></p>

<p align="center">
  <a href="../images/07_interior_com_placa.png">
    <img src="../images/07_interior_com_placa.png" alt="Base com a placa instalada" width="650">
  </a>
</p>
<p align="center"><em>Figura 7 — Base com a placa instalada.</em></p>

<p align="center">
  <a href="../images/09_vista_inferior.png">
    <img src="../images/09_vista_inferior.png" alt="Vista inferior: parafusos de fechamento e pés de borracha" width="650">
  </a>
</p>
<p align="center"><em>Figura 8 — Vista inferior: parafusos de fechamento e pés de borracha.</em></p>

### Ventilação

O arrefecimento é passivo, por convecção natural (efeito chaminé). O ar admitido pelas aberturas inferiores da base (Figura 8) escoa através da placa e é exaurido por aberturas nas paredes laterais, posicionadas na altura das fontes chaveadas, principais fontes de calor do conjunto (Figura 9).

<p align="center">
  <a href="../images/02_perspectiva_traseira.png">
    <img src="../images/02_perspectiva_traseira.png" alt="Perspectiva traseira, com as fendas laterais de saída de ar" width="650">
  </a>
</p>
<p align="center"><em>Figura 9 — Perspectiva traseira, com as fendas laterais de saída de ar.</em></p>

### Nervuras e robustez

Peças obtidas por FDM apresentam comportamento anisotrópico, com menor resistência na direção de empilhamento das camadas (eixo Z). Elementos esbeltos engastados em uma superfície, como espaçadores e colunas, concentram tensões na região do engaste quando submetidos a flexão ou ao torque de aperto. O projeto emprega nervuras de reforço em quatro regiões, aumentando a rigidez e distribuindo as tensões com baixo acréscimo de massa.

| Local | Solução | Função | Figura |
| --- | --- | --- | --- |
| Espaçadores da placa | Base cônica + 4 nervuras radiais a 90° | Distribuir no fundo os esforços de aperto e de flexão | 10 |
| Colunas da tampa (~30 mm) | Base cônica + 4 nervuras; 3 conectadas às paredes, 1 interna triangular (gusset) | Aumentar a rigidez à flexão e reduzir a concentração de tensões no engaste | 11 |
| Painel superior da tampa | Malha de nervuras na face interna | Limitar a deflexão sob carga distribuída ou pontual | 11 |
| Fundo da base | Malha de nervuras de 1,6 × 2 mm | Aumentar a rigidez e reduzir o empeno por tensões térmicas residuais | 12 |

<p align="center">
  <a href="../images/13_detalhe_espacador.png">
    <img src="../images/13_detalhe_espacador.png" alt="Detalhe de um espaçador: base cônica, 4 nervuras radiais e inserto" width="650">
  </a>
</p>
<p align="center"><em>Figura 10 — Detalhe de um espaçador: base cônica, 4 nervuras radiais e inserto.</em></p>

<p align="center">
  <a href="../images/08_tampa_por_dentro.png">
    <img src="../images/08_tampa_por_dentro.png" alt="Face interna da tampa: colunas de fixação e malha de nervuras" width="650">
  </a>
</p>
<p align="center"><em>Figura 11 — Face interna da tampa: colunas de fixação e malha de nervuras.</em></p>

As nervuras do fundo foram posicionadas de modo a não interferir com os componentes da face inferior da placa, mantendo distância mínima de 1,63 mm em relação aos espaçadores.

Os pontos de fixação do conector IEC e dos bornes possuem ressaltos (bosses) apoiados em pilares que se estendem até o fundo, transferindo à base os esforços de inserção e extração de cabos (Figura 12).

<p align="center">
  <a href="../images/11_base_fixacao_traseira.png">
    <img src="../images/11_base_fixacao_traseira.png" alt="Base vista pelo lado do painel de energia: malha de nervuras do fundo e ressaltos dos bornes" width="650">
  </a>
</p>
<p align="center"><em>Figura 12 — Base vista pelo lado do painel de energia: malha de nervuras do fundo e ressaltos dos bornes.</em></p>

### Componentes e fixadores

Além das peças impressas, o conjunto utiliza os componentes listados abaixo. A lista completa de materiais (BOM), incluindo condutores e terminais, consta em planilha separada.

| Item | Especificação | Qtde | Uso |
| --- | --- | --- | --- |
| Conector IEC C14 | Bulgin PX0580/28 + capa isolante 11328 | 1 | Entrada AC |
| Chave gangorra snap-in | Moldura 21 × 15 mm | 1 | Interruptor liga/desliga |
| Porta-fusível de painel | Rosca 7/16", com porca + fusível 5 × 20 mm | 1 | Proteção da entrada AC |
| Borne com haste M3 | 1 vermelho, 1 preto, haste ≥ 10 mm | 2 | Saída de sinal |
| Inserto M3 a quente | M3 × 5,7 mm, furo Ø 4,0 mm | 12 | 4 espaçadores, 4 colunas, 2 conector IEC, 2 bornes |
| Parafuso M3 × 6 mm | Cabeça panela ou cilíndrica | 4 | Placa nos espaçadores |
| Parafuso M3 × 10 mm | Allen, panela ou cilíndrica (cabeça até Ø 6,5 mm) | 4 | Fechamento da tampa |
| Parafuso M3 × 8 mm | Cabeça panela | 2 | Fixação do conector IEC |
| Pé de borracha adesivo | Ø 10 mm, ~2,5 mm de altura | 4 | Rebaixos nos cantos do fundo |

### Acabamento e modelagem

A identificação WAVEFORM GENERATOR, o logotipo do IFSC e as marcações OUTPUT e AC IN são incorporados à geometria e produzidos durante a impressão, dispensando etiquetas adesivas (Figura 3). Os parafusos de fechamento estão localizados na face inferior, junto aos pés de borracha, sem fixadores aparentes nas faces externas (Figura 8).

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


