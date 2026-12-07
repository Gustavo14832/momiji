#!/bin/sh
# Bundle the published Git history and archive the pinned dependency sources for offline use.
set -eu
cd "$(git rev-parse --show-toplevel)"
rev=$(git rev-parse HEAD)
dest=${1:?Pass an output directory outside the working tree}
mkdir -p "$dest"
dest=$(cd "$dest" && pwd)
archive="$dest/Momiji-TV-codigo-e-historico-$rev.tar.gz"
if test -e "$archive"; then echo "Archive already exists: $archive" >&2; exit 1; fi
git diff --quiet HEAD --ignore-submodules=dirty || { echo "Commit tracked changes before archiving" >&2; exit 1; }
test "$(git rev-parse --is-shallow-repository)" = false || { echo "Fetch the full project history before archiving" >&2; exit 1; }
tmp=$(mktemp -d "$dest/.momiji-source.XXXXXXXX")
trap 'rm -rf "$tmp"' EXIT
git submodule status --recursive > "$tmp/submodules.txt"
if grep -q '^[-+U]' "$tmp/submodules.txt"; then
    echo "Initialize the pinned submodules with git submodule update --init --recursive" >&2
    exit 1
fi
branch=$(git symbolic-ref --short HEAD)
test "$(git rev-parse "refs/remotes/origin/$branch")" = "$rev" || { echo "Publish this revision before archiving" >&2; exit 1; }
git bundle create "$tmp/project.bundle" HEAD "refs/heads/$branch" --remotes=origin --tags
git bundle verify "$tmp/project.bundle"
git archive --prefix=source/ --format=tar HEAD > "$tmp/source.tar"
export MOMIJI_ARCHIVE_TMP="$tmp"
git submodule foreach --quiet --recursive '
    git archive --format=tar --prefix="source/$displaypath/" "$sha1" > "$MOMIJI_ARCHIVE_TMP/dependency.tar" &&
    tar -Af "$MOMIJI_ARCHIVE_TMP/source.tar" "$MOMIJI_ARCHIVE_TMP/dependency.tar"
'
printf '%s\n' "$rev" > "$tmp/REVISION"
cat > "$tmp/LEIA-ME.txt" <<'TEXT'
Verifique os arquivos com sha256sum -c SHA256SUMS.
Extraia source.tar para obter a árvore de compilação, incluindo os submódulos fixados.
Para recuperar o repositório Git, execute git clone project.bundle momiji-restaurado.
Confira REVISION com git rev-parse HEAD. Consulte os branches disponíveis com git bundle list-heads project.bundle.
Para voltar a buscar atualizações, configure origin para https://github.com/Gustavo14832/momiji.git.
O histórico do projeto está no bundle. O snapshot offline inclui a revisão exata de cada dependência em submodules.txt.
TEXT
(cd "$tmp" && sha256sum project.bundle source.tar REVISION submodules.txt LEIA-ME.txt > SHA256SUMS &&
 tar -czf deliverable.tar.gz project.bundle source.tar REVISION submodules.txt LEIA-ME.txt SHA256SUMS)
mv "$tmp/deliverable.tar.gz" "$archive"
sha256sum "$archive"
