#!/usr/bin/env sh
# Host contract suite. Requires kotlinc and a JDK, without Android or Sony.
set -eu
cd "$(dirname "$0")/../.."
suite=$(mktemp -d)
trap 'rm -rf "$suite"' EXIT
src=android/app/src/main/java/com/metallic/chiaki
kotlinc "$src/common/PsnAccount.kt" "$src/regist/PsnSignInAttempt.kt" \
    "$src/regist/PsnWebSession.kt" "$src/main/PsnConsoleRefresh.kt" test/psn-host/*.kt -include-runtime -d "$suite/contracts.jar"
java -jar "$suite/contracts.jar"
