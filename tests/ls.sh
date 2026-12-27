#!/bin/sh

. "tests/lib.sh"

trap cleanup EXIT
set -e

WORKDIR=$(mktemp -d)
SRCDIR="tests/fixtures/source"

cleanup() {
    set +e # Don't care about errors here.
    if [ -n "$WORKDIR" ]; then
        rm -rf "$WORKDIR"
    fi
}

(cd "$SRCDIR" && find .) | sed -e 's,^\./,,' | grep -v '^\.$' | sort > "$WORKDIR/files"

for image in $sq_test_sfs; do
    echo "Listing $image..."
    ./squashfuse_ls "$image" | sort > "$WORKDIR/ls"
    if ! diff -u "$WORKDIR/files" "$WORKDIR/ls" ; then
        echo "Found differing files!"
        exit 1
    fi
done

echo "Success."
exit 0
