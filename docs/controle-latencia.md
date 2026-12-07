# Resposta do controle na Mi Box

Em Configurações → Controles, **Resposta imediata dos analógicos** pede ao Android 11 ou posterior que entregue os movimentos da classe joystick assim que estiverem disponíveis. O pedido acompanha o foco na janela de streaming e é retirado quando a janela perde o foco. O padrão é ligado na Box identificada como `twilight`. Um valor salvo pelo usuário tem precedência. Botões digitais usam KeyEvent; gatilhos podem ser eixos ou teclas conforme o controle. O envio nativo acorda por sinal quando o estado muda. Os 200 ms no emissor são o prazo de espera quando não há novidade.

## Ensaio local

No Termux, três repetições de três segundos por cenário alimentaram o emissor C do projeto com posições identificáveis. O ponto de chegada foi a chamada de envio ao transporte, substituída por um coletor local. O gerador usou relógio monotônico e duas formas de entrega: a posição mais recente a cada atualização de 60 Hz, ou cada amostra assim que chegava. O instante inicial é programado pelo gerador. Os números incluem o agendamento local; não incluem Bluetooth, Android InputDispatcher real, PSN, o jogo ou HDMI. Os percentis abaixo contam as amostras que chegaram ao coletor.

| Cenário | P50/P95 com lote (ms) | P50/P95 imediato (ms) | Amostras emitidas, lote / imediato |
| --- | --- | --- | --- |
| Movimentos espaçados, 17 Hz | 8,243 / 16,062 | 0,154 / 0,254 | 153 / 153 |
| Movimento contínuo, 125 Hz | 4,720 / 8,087 | 0,152 / 0,343 | 540 / 1.125 |
| Movimento contínuo, 250 Hz | 2,569 / 4,102 | 0,145 / 0,412 | 540 / 2.244 de 2.250 |

No controle separado de botão digital, 99 de 99 transições chegaram ao transporte. O tempo entre a entrega ao emissor e essa chamada foi 0,041 ms na mediana e 0,067 ms no P95. Os dados quantificam uma espera evitável se o sistema estiver agrupando eixos. A entrega efetiva depende do Android e do controle.

Para comparar no futuro, manter HEVC direto, resolução, frequência, bitrate e filtros constantes. Alternar a opção em A/B e B/A. Em uma rotação contínua, observar pausas e tempo de resposta. Mais eventos por segundo podem disputar CPU com a apresentação ou gerar mais pacotes de controle. A diferença física do botão ao primeiro pixel exige medição externa, por exemplo vídeo de alta velocidade mostrando o comando e a tela juntos. Em 240 fps, cada quadro da câmera corresponde a aproximadamente 4,17 ms.

Referências: [API Android de entrega de movimento](https://developer.android.com/reference/android/view/View#requestUnbufferedDispatch(int)) e [tratamento dos lotes no Android 11](https://android.googlesource.com/platform/frameworks/base/+/android-11.0.0_r1/core/java/android/view/ViewRootImpl.java).

## Referência para as próximas versões

A implementação de referência é o [commit 8156774f](https://github.com/Gustavo14832/momiji/commit/8156774fa7e96b3263a4312fd69be5dd2e6de04b). Em revisões da entrada do controle, verificar o padrão ligado na `twilight`, o respeito à escolha salva de desligar, a recuperação do foco ao voltar à partida e a entrega tanto do pressionamento quanto da soltura dos botões. Se uma mudança alterar o agrupamento dos analógicos ou aumentar o trabalho por evento, informar o possível impacto na mira e nas pausas durante giros contínuos. Usar o [perfil de suavidade](remote-image.md) como referência de vídeo.

A 60 Hz, o intervalo entre atualizações é de 16,67 ms. Sob chegadas uniformes, aguardar o próximo lote acrescenta em média 8,33 ms. Os 8,09 ms observados no ensaio de movimentos espaçados são a diferença entre as medianas até o coletor local. O ganho do movimento físico à primeira imagem na Mi Box segue sem medição.

O [código de entrada do Android](https://android.googlesource.com/platform/frameworks/native/+/48f26a3c63d9d96f2dab906b81142aaa9ecd03c9/libs/input/InputConsumerNoResampling.cpp) inclui o joystick entre as fontes que podem ter movimentos agrupados. Li e colaboradores encontraram esperas de sincronização em diferentes etapas de plataformas de streaming; sua intervenção envolveu também o servidor. A dissertação de Chahar Langi estuda como atraso e variação da rede afetam a experiência em realidade virtual. Esses estudos fundamentam a avaliação conjunta de resposta e cadência. A medição específica da Box exige comparar a opção ligada e desligada com o mesmo controle, cena e saída de vídeo. [USENIX NSDI 2025](https://www.usenix.org/conference/nsdi25/presentation/li-yang) · [Universidade de Pádua](https://thesis.unipd.it/handle/20.500.12608/87670) · [Medição física no ITBA, capítulo 4](https://ri.itba.edu.ar/bitstream/123456789/1882/1/Proyecto_Final_Raies.pdf#page=40)
