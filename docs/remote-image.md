# Imagem remota para a Mi Box S de terceira geração

Para a unidade do proprietário e seu AOC Full HD em SDR, a primeira comparação é Sharp, 1920×1080, até 60 FPS, HEVC SDR, proporção Ajustar e saída HDMI 1080p. Selecionar 100 Mbps no perfil remoto para o primeiro ensaio e repetir a mesma cena em 80 e 60. Na Box identificada como `twilight`, o padrão do perfil Nítida remoto é solicitar 100 Mbps. O ajuste de 25 Mbps continua disponível. Registrar resolução decodificada, bitrate de vídeo montado, perdas, recuperação e pausas durante movimento.

Para o Momiji na Mi Box S de 3ª geração, o perfil inicial usa HEVC SDR com saída direta, sem filtros. Na partida relatada pelo proprietário, o analógico respondeu melhor com essa saída. A opção Vulkan continua disponível para comparações na mesma cena. O aparelho escolhe o componente MediaCodec; o Momiji pede a frequência do stream ao Android e a saída HDMI de 60 Hz depende do modo ativo na Box. Configurações já salvas continuam valendo. O relato e as simulações de fila não quantificam o ganho de latência do caminho direto na Box.

No Vibepollo, fec_percentage = 1 configura no host uma proporção nominal de pacotes de correção por dados. A paridade efetiva depende da divisão em blocos. O controle de two-pass pertence ao encoder NVENC no host. No protocolo PS5 aqui implementado não há campo verificado para solicitar esse percentual ou selecionar multipass. Preservar o FEC recebido. Manter filtros extras desligados e observar padrão, faixa e transferência de cor antes de interpretar ou mudar yuvCoefficient.

## Preservação da suavidade em futuras mudanças

A referência é o perfil do commit `7c82024b` para PS5 remoto na `twilight`. Em cada revisão que altere esse perfil, indicar ao proprietário qual etapa muda e o possível efeito sobre a resposta do controle ou a regularidade do movimento. Conferir tanto uma instalação sem preferências quanto uma atualização com escolhas salvas.

Com Vulkan desligado, a redução de faixas de cor (debanding) e o upscaling compatível também precisam estar desligados para o decoder entregar diretamente à SurfaceView. Conferir esse caminho ao alterar preferências, filtros ou superfícies. Revisar também mudanças que aumentem a fila de vídeo, alterem a recuperação de quadros atrasados ou mudem o pedido de frequência à tela. Ao comparar renderizadores, manter codec, resolução e bitrate iguais e registrar qualquer variação do sinal recebido. Distinguir o efeito previsto de um efeito observado no aparelho.

## Origem e escopo

As metas de 60 FPS, os ensaios do sincronizador e os critérios para preservar a imagem estão no [plano de suavidade remota](remote-smoothness.md).

O renderizador, shaders, testes e pacer provêm do [MiWire em 3eab7dc1](https://github.com/Gustavo14832/MiWire/tree/3eab7dc17cd0a221ce49cb3af0b290d377e02298/app/src/main/jni/vulkan). A licença copiada acompanha o código. A ponte JNI, integração Android, estatísticas e retorno à superfície direta foram adaptados para o Momiji. Este recorte usa o driver do sistema e o modo Balanced. Não inclui PyroWave, Turnip ou o perfil MiBox60Hz das revisões posteriores.

Referências: [Configuração do Vibepollo](https://github.com/Nonary/Vibepollo/blob/master/docs/configuration.md), [negociação do Momiji](../lib/src/launchspec.c), [montagem e FEC](../lib/src/frameprocessor.c).
