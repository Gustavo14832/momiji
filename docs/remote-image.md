# Imagem remota para a Mi Box S de terceira geração

Para a unidade do proprietário e seu AOC Full HD em SDR, a primeira comparação é Sharp, 1920×1080, até 60 FPS, HEVC SDR, proporção Ajustar e saída HDMI 1080p. Selecionar 100 Mbps no perfil remoto para o primeiro ensaio e repetir a mesma cena em 80 e 60. O padrão existente de 25 Mbps continua disponível. Registrar resolução decodificada, bitrate de vídeo montado, perdas, recuperação e pausas durante movimento.

Em Jogar longe de casa, selecionar HEVC com Vulkan. O proprietário observou que HEVC só apresentou movimento correto com Vulkan no MiWire em sua unidade. No Momiji isso permanece uma hipótese a confirmar com o mesmo teste. MediaCodec decodifica e Vulkan apresenta. O modo Balanced evita depender dos timestamps do host Sunshine. A saída direta serve para comparação e recuperação. Nem 100 Mbps efetivos, nem mapeamento físico 1:1, nem 60 imagens distintas são garantidos pelo pedido da sessão.

No Vibepollo, fec_percentage = 1 configura no host uma proporção nominal de pacotes de correção por dados. A paridade efetiva depende da divisão em blocos. O controle de two-pass pertence ao encoder NVENC no host. No protocolo PS5 aqui implementado não há campo verificado para solicitar esse percentual ou selecionar multipass. Preservar o FEC recebido. Manter filtros extras desligados e observar padrão, faixa e transferência de cor antes de interpretar ou mudar yuvCoefficient.

## Origem e escopo

As metas de 60 FPS, os ensaios do sincronizador e os critérios para preservar a imagem estão no [plano de suavidade remota](remote-smoothness.md).

O renderizador, shaders, testes e pacer provêm do [MiWire em 3eab7dc1](https://github.com/Gustavo14832/MiWire/tree/3eab7dc17cd0a221ce49cb3af0b290d377e02298/app/src/main/jni/vulkan). A licença copiada acompanha o código. A ponte JNI, integração Android, estatísticas e retorno à superfície direta foram adaptados para o Momiji. Este recorte usa o driver do sistema e o modo Balanced. Não inclui PyroWave, Turnip ou o perfil MiBox60Hz das revisões posteriores.

Referências: [Configuração do Vibepollo](https://github.com/Nonary/Vibepollo/blob/master/docs/configuration.md), [negociação do Momiji](../lib/src/launchspec.c), [montagem e FEC](../lib/src/frameprocessor.c).
