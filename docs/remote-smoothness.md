# Suavidade em Jogar longe de casa

Perfil de referência para PS5, Xiaomi TV Box S de 3ª geração e tela Full HD SDR. A meta é apresentar um quadro novo a cada 16,67 ms a 60 Hz, inclusive nos piores 1% dos intervalos, com zero descartes evitáveis e atraso de controle estável ao longo de horas. Um stream a 60 FPS pode carregar imagens repetidas pelo jogo. A taxa de apresentação sozinha não permite contar os quadros distintos produzidos por GTA VI.

## Configuração de referência

Usar o perfil remoto Sharp em 1920×1080, até 60 FPS, HEVC SDR, saída direta, proporção Ajustar e saída HDMI 1080p60. Selecionar 100 Mbps para o primeiro ensaio. Comparar Vulkan Balanced como segunda condição, mantendo o codec e o bitrate. O número selecionado é um pedido ao PS5. Registrar a resolução decodificada e a taxa de vídeo recebida no percurso real entre as duas casas. Uma redução observada nessas medidas invalida uma comparação de suavidade a qualidade constante. [Perfil de imagem e negociação](remote-image.md)

Manter a fila limitada e a apresentação sincronizada com a tela. Preservar pixels, proporção, faixa de cor e precisão de saída ao testar cada mudança. Usar o mesmo perfil, com filtros extras e dithering desligados. Evitar suavização por interpolação, resolução dinâmica adicionada pelo cliente, redução automática de bitrate, nitidez artificial ou descarte periódico para produzir um contador estável. Preservar a superfície direta como alternativa de recuperação e comparação.

O renderizador seleciona explicitamente uma superfície SDR com pelo menos oito bits por componente RGB. Dá preferência a UNORM, que preserva os valores já codificados recebidos pelo shader. Se o driver oferecer apenas um formato sRGB compatível, o shader compensa a conversão automática de escrita. Isso evita aplicar a curva duas vezes e clarear os tons médios e escuros. A checagem numérica dos 256 níveis de entrada de oito bits reproduz os 256 códigos após a ida e a volta. A conferência no monitor inclui também o decoder, a composição do Android e a saída HDMI. [Especificação Vulkan](https://docs.vulkan.org/spec/latest/chapters/framebuffer.html)

## Evidência do simulador

Cada resultado é a média de 20 alinhamentos entre a origem e a tela, com 10 minutos medidos por alinhamento após 3 segundos de aquecimento. Os alinhamentos compartilham a mesma sequência de atrasos. A espera termina na decisão do sincronizador de quadros, antes da exibição física. O modelo fornece tempos de origem ao modo HostTimed.

O [registro do ensaio](suavidade-ensaio.txt) inclui revisões dos dois projetos, parâmetros, resultados completos e programa para reprodução.

| Origem e tela | Balanced atual | HostTimed experimental |
| --- | --- | --- |
| 60/60, variação de chegada até 4 ms | 0 descartes, 0 intervalos longos, espera de 9,66 ms | Mesmo resultado |
| 60/60, mais 25 ms em 1% dos quadros | 229,00 descartes, 229,05 intervalos longos, espera de 22,31 ms | 56,25 descartes, 56,25 intervalos longos, espera de 30,82 ms |
| 60/60, mais 12 ms em 10% | 0 descartes, 0,05 intervalos longos, espera de 20,94 ms | 0 descartes, 0,10 intervalos longos, espera de 20,94 ms |
| Origem a 60 e tela a 59,94 Hz | 35,35 descartes, 0 intervalos longos | 35,85 descartes, 0 intervalos longos |

Um intervalo longo no ensaio significa que uma imagem permaneceu por mais de uma atualização. A 60,000 quadros/s contra 60000/1001 Hz chegam aproximadamente 36 quadros a mais do que cabem na tela em 10 minutos. Usar a frequência efetiva antes de atribuir um descarte ao cliente. O Android considera o pedido de frequência junto com outros fatores. [API de frequência do Android](https://developer.android.com/media/optimize/performance/frame-rate)

## O que o painel mede nesta revisão

Os descartes por pacing e por transbordamento acumulam desde a criação do renderizador. A ocupação da fila é uma amostra instantânea. Quando Vulkan fornece `actualPresentTime`, o painel usa os últimos 1.200 intervalos da swapchain corrente. Após 100 intervalos, exibe a taxa média de apresentação (número de intervalos dividido pela duração total), média e desvio padrão dos intervalos, P50/P95/P99, máximo da janela e 1% low. A partir de 1.000 intervalos, também exibe P99,9 e 0,1% low. Cada low é o inverso do tempo médio da fração mais lenta, arredondando para cima o número de intervalos. Os percentis usam o posto mais próximo por excesso. O desvio padrão descreve a variação da apresentação; medir jitter de rede exige observar chegadas de pacotes. [Tempos do driver Vulkan](https://docs.vulkan.org/refpages/latest/refpages/source/VkPastPresentationTimingGOOGLE.html)

O painel sinaliza a ausência da extensão, amostras insuficientes e tempo desde o último registro quando superior a dois segundos. Pausas entre registros contam no intervalo; falta de relatórios pode se parecer com um engasgo. A troca de swapchain inicia uma nova janela. Essa medição não identifica imagens repetidas pelo jogo, o bitrate de origem ou perturbações introduzidas pela saída HDMI. [Consulta ao histórico do driver](https://docs.vulkan.org/refpages/latest/refpages/source/vkGetPastPresentationTimingGOOGLE.html)

Teste host reproduzível da janela e dos cálculos:

```sh
V=android/app/src/main/cpp/vulkan
c++ -std=c++17 -Wall -Wextra -Werror -I"$V" "$V/tests/presentation_intervals_test.cpp" -o /tmp/momiji-intervals
/tmp/momiji-intervals
```

## Próximas mudanças, em ordem de validação

1. Derivar o tempo nominal de cada quadro da sequência de vídeo do PS5. Preservar lacunas, tratar a virada do contador e reiniciar na reconexão. Separar cabeçalhos de configuração, tempo de origem estimado, chegada, saída do decoder e apresentação. O contador incremental atual do MediaCodec não fornece os tempos de apresentação do host exigidos pelo HostTimed. [Decoder Android](../android/app/src/main/cpp/video-decoder.c)
2. Ampliar a medição por sessão. Registrar taxas recebida, decodificada, submetida e apresentada, perdas e recuperações na rede, descartes no decoder, na fila e no sincronizador. Complementar a janela de apresentação com o pior intervalo acumulado da sessão e intervalos acima de 1,5 período da tela por minuto. Guardar pausas e períodos sem amostras, indicando sua origem quando conhecida. Medir frequência efetiva, ocupação da fila e atraso de controle separadamente. Evitar coleta cara e logs por quadro com o painel fechado.
3. Comparar Balanced com reserva adaptativa limitada e apresentação antecipada, usando a mesma captura. Ensaiar o teto de 10 ms do MiWire e outras reservas, incluindo zero. Reduzir a reserva gradualmente quando a rede estabilizar. Testar rajadas, callbacks VSync ausentes e prevenção de duplicatas. Em um ensaio separado do MiWire, antecipar corrigiu 120 oportunidades perdidas por callbacks omitidos, mas as 120 oportunidades sem quadro de origem continuaram sem quadro. O benefício depende da causa do engasgo. Manter perfis Instant, Ultra Smooth, Extreme Smooth e MiBox60Hz como candidatos até medir regularidade e atraso na Box.
4. Comparar na Box o caminho Vulkan com importação de AHardwareBuffer e a SurfaceView direta. Avaliar AChoreographer e liberação temporizada do MediaCodec no caminho direto somente com timestamps válidos. Medir custo de GPU, alocações, trabalho na thread principal e efeitos da composição. Examinar modo jogo/ALLM, modo sustentado, temperatura, ADPF, prioridade de threads e o overlay experimental do MiWire um por vez. Avaliar NEON, LTO ou PGO com perfil de CPU e manter ARMv7 funcional. Preservar proteções térmicas. Uma mudança entra no perfil recomendado após ganho repetível sob carga sustentada, sem piora de imagem ou de resposta incompatível com jogar.

## Critério do ensaio físico

Repetir uma cena com movimento de câmera e detalhe fino em ordem A/B e B/A no modo remoto. Conferir texto, linhas finas, níveis próximos do preto, gradientes e recorte antes e depois. Registrar bitrate, resolução, frequência HDMI, temperatura e todos os descartes durante a mesma cena e uma sessão longa. Usar inicialmente um jogo com saída conhecida a 60 quadros distintos por segundo para separar a cadência do cliente da cadência do jogo. Validar GTA VI à parte. A meta de zero exige conferir os contadores absolutos e o pior intervalo também. Um único engasgo numa sessão longa pode passar despercebido na média e no 1% low.
