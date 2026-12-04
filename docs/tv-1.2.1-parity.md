# Comparação com o APK Momiji TV 1.2.1

## Origem e limites da comparação

A auditoria partiu do PR 1 em `b32d59a14a0dcd7451148c73757cd59ea7171fc9`. A comparação de recursos usa a árvore da candidata em `0aea9745664e6c9d5acdb62aab28f1561ae0699d`, mais as restaurações descritas abaixo. Os resultados de hardware têm uma coluna própria porque a comparação estática não mede o comportamento do sistema Android, do PS5 ou do XEQ.

| Referência Git na primeira inspeção | Commit | Relação com b32d59a1 |
| --- | --- | --- |
| main | 126bb0da0851a6260237cc8fc0b39ebb40a66a62 | Ancestral, 34 commits atrás |
| twilight/max-image-quality | 494328a62b2540da6d5828b4f8ff9bdc1ba2e33c | Ancestral, 33 commits atrás |
| twilight/remote-hevc-vulkan | adcc0c225772b487d84304fca36595bccdc1aa0e | Ancestral, 30 commits atrás e base do PR 1 |
| feature/audio-xeq-tv-validation | b32d59a14a0dcd7451148c73757cd59ea7171fc9 | Cabeça recuperada antes das intervenções desta sessão |

O remoto anunciou quatro branches e o PR 1. A consulta a tags e releases do fork retornou zero. A API devolveu 422 para a consulta direta ao commit original `d92b41c16865d5bd39c0eb008ab47b80bf206834`. Na inspeção dos Actions, as 35 execuções consultadas eram do fluxo de validação Audio/XEQ, nenhuma tinha o SHA original. Os 16 artefatos então listados tinham nomes de candidata. A consulta identifica execuções e nomes publicados; conteúdo de artefato expirado ou indisponível continua desconhecido. O clone local recente não continha o commit original nem stashes. Seu reflog começava no clone da branch e `git fsck --unreachable --no-reflogs` encontrou um commit de instrumentação Vulkan desta sessão. [Histórico da recuperação](https://github.com/Gustavo14832/momiji/pull/1)

A busca por nomes no diretório pessoal do Termux e nos diretórios legíveis do armazenamento compartilhado encontrou o APK 1.2.1 e um APK 1.1.5. Não localizou o ZIP de histórico, o APK 1.2.0, os pacotes de recuperação e evidências, relatórios ou planos solicitados. A área privada de outros aplicativos e a Biblioteca do ChatGPT não fizeram parte dessa busca. Para recuperar a autoria, fontes e objetos Git originais, o item prioritário é `Momiji-TV-1.2.1-codigo-e-historico.zip`. As capturas, contratos e evidências visuais devem vir de `Momiji-TV-1.2.1-recuperacao-e-testes.zip` ou `Momiji-TV-1.2.1-evidencias.zip` se disponíveis.

## Identidade e conteúdo da referência

O APK encontrado tinha 8.533.971 bytes, SHA-256 `4c5f1ccec1ab47ec90fa87f3f436f77fead9a198fc92608804faf4406c5e2c25`, código 29, nome `1.2.1-mibox`, pacote `io.github.gustavo14832.momiji.tv`, SDK mínimo 24 e alvo 36. O manifesto compilado declara a categoria game, banner TV, ícone do launcher e a configuração de Game Mode. A tabela de recursos e os APKs de ensaio foram inspecionados com AAPT2. O DEX, as bibliotecas ELF e a tabela de recursos são identificados pelos bytes descomprimidos de cada entrada ZIP.

| Entrada no APK de referência | SHA-256 descomprimido |
| --- | --- |
| classes.dex | f0b49ef301a523923896a385f555eec74c0a1ff9c0f092feb6d28be947f48300 |
| resources.arsc | cbc625db0c0a9f75a12a9c2d48d0793ebd3224dece91b2e8d4a0801e9808e0b6 |
| arm64-v8a/libchiaki-jni.so | b6650728bfd92bb004032a20ede2277299a94bffb71e84ae55d8bd5ba96df311 |
| arm64-v8a/libtwilight-vulkan.so | c8f889cd3e87c84f5dfff3e0c1b1fc2f43af0708c5799cbf8cb7d10305dd0651 |
| armeabi-v7a/libchiaki-jni.so | 66fb06e6d3677554f25320d953c237ccee9bb68d5f9dbedd89d0a8a3a21f20a0 |
| armeabi-v7a/libtwilight-vulkan.so | e7a116ef909f47f5bae8b796df5cff3d8f2f9c6e1546e10755ddc87df75f0d5f |

O DEX declara 2.438 classes. Entre os descritores preservados aparecem PsnAccount, MainActivity, PsnSignInActivity, StreamAudioFocus, StreamSession, StreamActivity e VulkanOutput. A referência tem 701 entradas XML sob res/; a tabela abrange dependências AndroidX/Material além dos recursos escritos pelo projeto.

## Matriz por funcionalidade

| Área | Evidência comparada | Situação e verificação restante |
| --- | --- | --- |
| Português, botões e plurais | 474 nomes de strings, arrays e plurais definidos nos XMLs default da árvore de base; 452 possuem valor compilado de referência. Restauração de 174 entradas, incluindo mapeamento de controle, temperaturas, flexões, percentuais e espaço intencional no sufixo do RTT. | Após recompilar e linkar os quatro XMLs em APK de ensaio, 452/452 valores default comuns coincidiram, incluindo formatos e ordem dos arrays. 22 recursos da candidata não têm correspondente na referência. Este total não inclui textos da referência sem recurso homônimo na árvore, texto em código ou textos fornecidos por dependências. Executar o verificador no APK final, cujo shrinker pode remover recursos. |
| Paleta e tela inicial | Os oito valores tv_* da paleta comum coincidem, incluindo preto puro e laranja. O layout activity_main possui 37 nós em cada versão. Na base faltavam os IDs brandLabel, headerSubtitle e contentLayout. O tipo de emptyInfoImageView também diferia. O drawable tv_card_art constava somente na referência. | Paridade parcial. Inspecionar a organização, os cartões, a navegação e o foco após voltar de diálogos, no monitor e com o controle físico. |
| Cartão e controles do console | item_display_host tinha 11 nós no original e 10 no checkout auditado. No original, card é LinearLayout, menuButton é AppCompatImageButton e primaryActionButton é AppCompatTextView. O checkout usava MaterialCardView e MaterialButton. | Comparar interações do clique/pressionamento longo, ações por console e comportamento D-pad antes de substituir widgets. Os bindings dependem de seus tipos. |
| Preferências, Room, documentos | A configuração local de compilação usa .recovery, código 30, duas ABIs, R8 e shrinkResources. A configuração isola a candidata durante os testes. | Validar importação, exportação e leitura de dados antigos. Instalação paralela não exercita a migração de dados no pacote de produção. |
| Login PSN e ciclo de sessão | DEX original inclui PsnAccount e PsnSignInActivity. Reconstrução inclui revisão de conta, cache e tentativas nos commits d1cca41d e 8cae5754. O layout de cadastro do original inclui psnSignInEmbeddedGuideTextView, ausente na base. Há textos originais distinguindo falha de rede, serviço, recusa e resposta. | Comparar fluxo em WebView, cancelamento, token expirado, troca de conta, cache após reinício e uso remoto real. |
| Transporte, congelamento e encerramento | Os commits d27142c1, ea1b4ddc, 5c5fe1ae e f43df718 reconstroem proteção de sessão, cancelamento, ownership de sockets e alterações em Takion/RUDP. | Estabelecer cronologia de rede, decoder e renderizador durante uma falha física; a causa específica de Host is down continua sem reprodução controlada. |
| HEVC SDR, bitrate e cor | A história inclui o perfil de qualidade 494328a6, HEVC/Vulkan 9ae0c9c1 e a saída SDR adcc0c22. O APK original traz Vulkan nas duas ABIs. | Capturar bitrate solicitado, recebido, resolução do decoder, dataspace e modo HDMI em uma sessão PS5 remota. O teto aceito pelo host é desconhecido. |
| Vulkan e diagnósticos | A referência possui textos para estágios do decoder, componente, erros, amostras pendentes, draw rate de shader e perdas. Há instrumentação de RTT e percentis reconstruída em db28a5e2 e intervalos de apresentação em 0aea9745. | Conferir cobertura de cada métrica e os caminhos Vulkan/Surface, disponibilidade de actualPresentTime, quedas, 59,94/60 Hz e sessão longa. |
| Áudio e XEQ | A referência contém a classe StreamAudioFocus. A história da candidata inclui a ordem de redundância, mute e drenagem de PCM, compartilhamento de sessão AAudio, broadcasts e fallback. | Provar separadamente ordem de unidades Opus, formato real, sessão/rota, underruns e processamento XEQ desligado → ligado → desligado na Box. Medir atraso A/V e estabilidade via HDMI. |
| Atualização de produção | O APK identificado serve de referência binária para o script de compatibilidade e a futura prova de assinatura. | A instalação de produção precisa de mesmo certificado, ID, versionCode crescente e teste com dados existentes. Preservar a instalação estável e manter o pacote isolado até esse ponto. |

## Como repetir o teste dos recursos

Em uma máquina com Android Build Tools, passe os APKs original e candidato para o verificador. Ele confirma o SHA da referência e compara o que o Android realmente empacotou. Recursos originais comuns ausentes ou alterados fazem a verificação falhar. Recursos novos aparecem na contagem separada; exigem revisão de tradução e de comportamento.

```sh
python3 scripts/verify-tv-resource-parity.py Momiji-TV-1.2.1-mibox.apk recovery.apk \
    --aapt2 "$ANDROID_HOME/build-tools/36.0.0/aapt2"
```

Na validação com APK de ensaio, os arquivos arrays.xml, strings.xml, remote_vulkan.xml e tv_recovered_strings.xml foram compilados com `aapt2 compile --dir res -o resources.zip` e linkados com `aapt2 link -I android.jar --manifest AndroidManifest.xml -o fixture.apk resources.zip`. O projeto completo e a medição na TV têm validações independentes.

### Cartões de console e foco

Na recuperação posterior ao levantamento inicial, o layout específico de televisão voltou a ter os 11 nós do cartão de referência. O botão de opções e o título da ação usam os mesmos componentes do APK original. A variante de telefone conserva os componentes Material. O botão Menu, Y ou Start abre as opções existentes, e direita/esquerda deslocam o foco entre o cartão e seu próprio botão. A borda permanece ativa quando o botão recebe foco. Os PNGs de console já coincidiam com os da referência. No ensaio AAPT2, as sete árvores compiladas do layout, ícones e seletores coincidiram com a referência, comparando os atributos e as referências por nome. Uma alteração de 288 para 287 dp fez o teste falhar apenas no layout alterado.

A inspeção do DEX confirmou que a 1.2.1 diferenciava identidade da linha de alterações no conteúdo. A restauração usa UID PSN, ID persistido do endereço manual e ID de descoberta, com endereço como alternativa. O teste JVM cobre renomeação, edição de endereço, mudança de ordem, atualização de descoberta, duplicatas e remoção. A Mi Box ainda precisa de ensaio com múltiplos consoles, mudança de estado com o foco no cartão e fechamento das opções pelo controle.

```sh
test/console-host/run.sh
python3 scripts/verify-tv-card.py Momiji-TV-1.2.1-mibox.apk recovery.apk --aapt2 /caminho/para/aapt2
```
