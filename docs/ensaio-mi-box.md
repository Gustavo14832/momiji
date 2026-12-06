# Ensaio físico na Mi Box S de terceira geração

Use a candidata isolada e mantenha a 1.2.1 instalada. No artefato de CI, o APK Debug usa o certificado de desenvolvimento do runner e o pacote de recuperação. O APK Release sem assinatura requer assinatura para instalação. O certificado Debug pode mudar entre execuções de CI. Confira o certificado antes de tentar atualizar outra candidata já instalada. Se forem diferentes, preserve os dados da candidata e use a mesma compilação durante a comparação. A referência estável usa outra identidade. [Assinatura de aplicativos Android](https://developer.android.com/studio/publish/app-signing)

## Preparação

Ligue a TV Box ao monitor por HDMI e conserve o caminho monitor → saída analógica → caixa de som durante o ensaio. Confira no Momiji a indicação **Ethernet**, e no menu do monitor a resolução, frequência e modo SDR de entrada. Anote o jogo, modo gráfico, cena, sessão e a hora relativa de cada ocorrência. Use inicialmente uma cena repetível com movimento contínuo de câmera. Feche o painel de estatísticas durante a coleta principal e registre suas leituras em uma repetição equivalente.

Com um dispositivo previamente autorizado em `adb devices`, inicie o jogo pelo modo **Jogar longe de casa**. Aguarde o carregamento da cena e, no Termux ou no computador, execute o comando a partir do repositório. A saída JSONL é local. Escolha um arquivo novo para cada passagem.

```sh
python3 scripts/tv-session-probe.py --installation recovery --seconds 600 \
  --mbps 25 --renderer vulkan --xeq off --output passagem-a.jsonl
```

O script exige um único dispositivo conectado ou `--serial SERIAL_DA_BOX`. `--installation stable` seleciona a instalação 1.2.1 para a passagem de referência. As opções `--renderer`, `--xeq` e `--mbps` anotam suas escolhas. O script faz consultas de leitura. O retorno de Ctrl+C preserva as amostras já gravadas e escreve um resumo quando a interrupção ocorre durante a coleta. A frequência de leitura é de até uma consulta da camada por segundo. O serviço térmico, a memória e os dois registros numéricos de áudio são consultados a cada 30 s. Compare uma passagem com e outra sem a coleta para avaliar seu custo na Box.

## Passagens a comparar

1. **Imagem e rede.** Comece em 1080p60, HEVC SDR, saída direta, proporção Ajustar, filtros desligados e pedido de 100 Mbps. Repita a mesma cena em A/B e B/A. Compare primeiro com Vulkan Balanced no mesmo bitrate. Para isolar o efeito do bitrate, volte à saída direta e repita com os valores menores disponíveis. Anote no painel a resolução efetivamente decodificada, o bitrate de vídeo reconstruído, a perda, FEC, rejeições e o RTT inicial com sua idade. Compare detalhes em movimento, gradientes, contornos e níveis de preto no monitor. Registre quedas de resolução. O bitrate reconstruído mede o payload de vídeo montado pelo cliente.
2. **Cadência e atraso.** Mantenha a cena e o perfil de imagem e compare Vulkan com a saída direta. Registre a frequência HDMI observada, FPS do decoder, P50/P95/P99/P99,9, lows, pior intervalo, ocupação e descartes onde disponíveis. Para medir o tempo entre controle e tela, filme o botão e o monitor juntos. Informe a taxa de quadros da câmera e repita a mesma ação. O script lê tempos do compositor. O conteúdo gerado pelo jogo pode repetir quadros.
3. **Áudio e XEQ.** Use a mesma passagem e o mesmo volume. Comece com XEQ desligado, ligue usando o preset habitual e desligue novamente. Registre esses três estados em arquivos separados. Para comparar a integração do Momiji, inicie uma nova sessão após mudar a preferência e anote também essa mudança. Registre, quando disponíveis, backend e formato efetivos do Oboe, taxa, canais, formato do decoder e presença de ID de efeitos válido. Confirme separadamente no XEQ que a sessão está ativa e, na saída analógica, se a mudança esperada ocorre. Um analisador/gravador externo com o mesmo trecho ajuda a verificar a diferença. Para A/V, filme ou grave um estímulo com imagem e som simultâneos. Anote cortes, estalos, diferença temporal e número de repetições. Repita após reconectar o HDMI entre passagens.
4. **Recuperação.** Cronometre o último movimento na tela e último som, marque se o controle ainda responde, em que etapa aparece a falha e se a sessão volta ao iniciar uma nova conexão. Em uma passagem separada, interrompa brevemente apenas o cabo Ethernet da Box e reconecte. Caso ADB também passe por Ethernet, registre o término da coleta e inicie outra depois da reconexão. Verifique se a mesma conta e os consoles permanecem. Compare os controles e o foco D-pad antes/depois, incluindo abrir, cancelar e fechar diálogos.
5. **Sessão longa.** Use inicialmente 30 minutos e depois algumas horas com os mesmos parâmetros. Mantenha as condições térmicas usuais. Observe se os piores intervalos, o PSS do processo, o estado térmico, a sincronização A/V e os sintomas mudam. Registre pausas deliberadas e alterações de saída com a hora relativa.

## Leitura do JSONL

| Campo | Interpretação |
| --- | --- |
| `refresh_period_ns` | Período nominal informado pelo compositor. A 60 Hz, cerca de 16.666.667 ns; a 60000/1001 Hz, cerca de 16.683.333 ns. |
| `new_intervals`, `worst_recent_ms`, `gaps_over_1_5_period` | Quantidade de intervalos novos, o pior neste lote e quantos ultrapassaram 1,5 período nominal. Os tempos vêm da segunda coluna de `SurfaceFlinger --latency`. |
| `baseline`, `discontinuities` | Primeiro histórico, superfície substituída ou histórico sem sobreposição. A comparação entre os dois lados da lacuna fica excluída. |
| `unchanged`, `no_layer_history`, `ambiguous_layer` | Histórico repetido, ausente ou ambíguo. Alguns firmwares não expõem tempos da camada. Uma lacuna pode resultar da coleta, da reprodução ou do driver. |
| `mean_fps`, `observed_seconds` | Taxa obtida pela contagem de intervalos dividida por sua duração somada. Compare o tempo observado com `elapsed_s`: uma grande diferença reduz a cobertura do resultado. |
| `low_1pct_fps`, `low_0_1pct_fps` | Inverso da média dos intervalos mais demorados de cada fração. Exigem, respectivamente, 100 e 1.000 intervalos observados. `presentation_jitter_stddev_ms` é o desvio padrão dos intervalos de apresentação. |
| `thermal_status`, `app_pss_kib` | Gravidade térmica do Android, de 0 a 6, e memória proporcional do processo em KiB, quando disponíveis. Para temperatura em °C seria necessário um sensor identificado. |
| `last_retained_audio_open`, `last_retained_decoder_output` | Última abertura e formato presentes entre as mensagens recentes do processo. Podem pertencer a uma sessão anterior no mesmo processo. `null` significa ausência de evidência. O número do ID da sessão fica fora do relatório. |

A coleta limita a seleção de camada à SurfaceView da StreamActivity do pacote escolhido. Para o áudio, o filtro na Box aceita apenas duas mensagens de formato inteiramente numérico, e o host valida os campos novamente. O JSONL guarda os valores selecionados e omite o serial, nomes de camada, credenciais, IPs, telas e logs brutos. A coluna de apresentação e a capacidade finita do histórico constam no código do Android. [FrameTracker do AOSP](https://android.googlesource.com/platform/frameworks/native/+/master/services/surfaceflinger/FrameTracker.cpp)

Execute `python3 test/tv-session-probe.py` para verificar a seleção ADB, a filtragem, a matemática e as descontinuidades com dados sintéticos.
