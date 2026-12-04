#!/usr/bin/env sh
set -eu
cd "$(dirname "$0")/../.."
suite=$(mktemp -d)
trap 'rm -rf "$suite"' EXIT
src=android/app/src/main/java/com/metallic/chiaki
kotlinc "$src/common/DisplayHost.kt" "$src/main/ConsoleRowIds.kt" \
    test/console-host/*.kt -include-runtime -d "$suite/contracts.jar"
java -jar "$suite/contracts.jar"
