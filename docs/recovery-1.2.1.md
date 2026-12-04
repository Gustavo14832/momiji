# Recuperação da versão Momiji TV 1.2.1

## Estado
Esta branch é uma reconstrução parcial, **não uma atualização de produção**. Base: adcc0c225772b487d84304fca36595bccdc1aa0e. O código exato da versão 1.2.1 (d92b41c16865d5bd39c0eb008ab47b80bf206834) não está disponível no repositório. A versão estável deve continuar instalada. O identificador isolado `io.github.gustavo14832.momiji.tv.recovery` evita substituição prematura.

Referência: APK 1.2.1-mibox, código 29, 8.533.971 bytes, SHA-256 `4c5f1ccec1ab47ec90fa87f3f436f77fead9a198fc92608804faf4406c5e2c25`. Identidade de produção `io.github.gustavo14832.momiji.tv`; SHA-256 do certificado `64b03827285befa3d0be43eaaf5c6b295e8b379410f08d015ad1d2e85a509927`. A chave privada nunca deve entrar no Git.

## Reconstrução realizada
- 5735 registros de recursos, 5296 identificadores, 623 XMLs compilados recuperados para inspeção local, não diretamente recompiláveis. 639 textos de configuração padrão. Paleta OLED #000000 / #FF963E.
- Comparação 1.2.0 → 1.2.1: 885 entradas ZIP idênticas, 74 alteradas, 1 nova, nenhuma removida; Vulkan binário idêntico para ambas as ABIs. DEX e núcleo JNI mudaram.
- 2b929c50a343259f857dbd5710df1d83465c6472: paleta, políticas Game Mode, padrões TV, descoberta local, Wi-Fi lock, preferências XEQ/fones, dependências protoc.
- 85c981b288b81dffb6400de8ebdcee19caafc446: foco de áudio, mute/drenagem PCM, sessão AAudio com fallback para saída normal.
- d1cca41d20d02e5b98b153abc47484cc4fb0427c: revisão de conta PSN, proteção de cache, refresh, perfil remoto e bitrate automático sem JNI.
- 8cae57546695440d6c9e3ccf9a082a74465e1da5: tentativas de login e serialização de limpeza de cookies WebView.

## Evidência desta reconstrução
- Host Kotlin: 11/11 contratos sobre PsnAccount.kt (blob a79009ba5574648e86a9748e5948ca144de4d475) e PsnSignInAttempt.kt (blob fe117ad3277eea901003d50626fed2c2f8186b54), com fronteiras simuladas; sem login Sony real.
- Host C: 8/8 contratos de ordenação da recuperação redundante de áudio; base falha 4/8. Código proposto audioreceiver.c blob 7429b1c0c4e68bea22ca172384ed6e73259ff1fe. Não mede qualidade sonora ou latência; sem Opus, rede ou Android.
- O fluxo CI anterior falhou por ausência de protoc. Dependências foram acrescentadas; não se presume sucesso da nova compilação.

## Bloqueios obrigatórios antes da entrega
- Restaurar e testar todas as correções nativas de rede/PSN (ownership, cancelamento, espera, Takion/RUDP, packetstats e feedbacksender), decoder e Surface; equivalência funcional do ciclo de sessão.
- Restaurar integralmente a interface TV original, recursos pt-BR, launcher/banner e foco D-pad; paleta isolada não comprova paridade.
- Testar foco, PCM, troca de rota, AAudio/Oboe, sessão de efeitos, funcionamento real XEQ e HDMI/monitor/caixa na Mi Box. Não assumir efeitos ou ganho de qualidade apenas pela sessão criada.
- Restaurar validação de documentos, ciclo de vida e preferências, e reproduzir a bateria histórica de testes.
- Compilar release ARM64/ARMv7, shrink/lint, verificar assinatura/alinhamento e testar instalação por cima da 1.2.1 mantendo dados.
- Só alterar o identificador de recuperação para o de produção, assinar com a chave original e usar versionCode >29 após passar os critérios de paridade. Nunca publicar a chave.

Até essas etapas estarem comprovadas, não rotular artefatos de CI ou desta branch como 1.2.2 de produção. Não fazer merge automático.
