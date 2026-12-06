#!/usr/bin/env sh
# Requires a JDK, kotlinc, curl, and sha256sum. Uses the app's Moshi version.
set -eu
cd "$(dirname "$0")/../.."
suite=$(mktemp -d)
trap 'rm -rf "$suite"' EXIT
if [ -n "${MOMIJI_DOCUMENT_JARS:-}" ]; then
    cp "$MOMIJI_DOCUMENT_JARS/moshi.jar" "$MOMIJI_DOCUMENT_JARS/okio.jar" "$suite/"
else
    repo=https://repo.maven.apache.org/maven2/com/squareup
    curl --retry 2 -fsSL "$repo/moshi/moshi/1.15.0/moshi-1.15.0.jar" -o "$suite/moshi.jar"
    curl --retry 2 -fsSL "$repo/okio/okio/2.10.0/okio-2.10.0.jar" -o "$suite/okio.jar"
fi
(cd "$suite" && sha256sum -c - <<'HASH'
350d48c34df4a8ef4f1475aa65ef0e54c4d8302a71efc9f6c09d0e98fd4c63c6  moshi.jar
a27f091d34aa452e37227e2cfa85809f29012a8ef2501a9b5a125a978e4fcbc1  okio.jar
HASH
)
deps="$suite/moshi.jar:$suite/okio.jar"
kotlinc -classpath "$deps" android/app/src/main/java/com/metallic/chiaki/common/SettingsDocument.kt \
    test/settings-document/Contracts.kt -include-runtime -d "$suite/contracts.jar"
java -cp "$suite/contracts.jar:$deps" com.metallic.chiaki.common.ContractsKt
