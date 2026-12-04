# Contratos de conta, login e listagem PSN

Execute `./test/psn-host/run.sh` com Kotlin 1.9.22 e um JDK no PATH. O script compila as classes de produção `PsnAccount`, `PsnSignInAttempt`, `PsnConsoleRefresh` e `PsnWebSession`. O diretório temporário é removido ao terminar.

Os 26 contratos cobrem preservação e renovação de credenciais, seleção de conta durante uma renovação, cancelamento de login, retornos repetidos, expiração e atualização manual da lista de consoles e ordem da limpeza de cookies. O teste usa armazenamento em memória, respostas Sony programadas e callbacks WebView controlados. A concorrência da renovação usa threads reais da JVM. Permanecem pendentes o login com uma conta real, a persistência após reinício do Android, a renderização da WebView e uma sessão remota.
