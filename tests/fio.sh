#!/bin/sh

. "tests/lib.sh"

# FIO stress tests for squashfuse_ll against a large shared fixture image.

if [ "$1" = "-s" ]; then
    SFLL_EXTRA_ARGS="-s"
    shift
fi
SFLL=${1:-./squashfuse_ll}
IMAGE=${2:-tests/fixtures/fio-$sq_fast_comp.sfs}

trap cleanup EXIT
set -e
WORKDIR=$(mktemp -d)

cleanup() {
    set +e # Don't care about errors here.
    if [ -n "$WORKDIR" ]; then
        if [ -n "$SQ_SAVE_LOGS" ]; then
            cp "$WORKDIR/squashfs_ll.log" "$SQ_SAVE_LOGS" || true
        fi
        if sq_is_mountpoint "$WORKDIR/mount"; then
            sq_umount "$WORKDIR/mount"
        fi
        rm -rf "$WORKDIR"
    fi
}

wait_sleeping=$(sq_skip_notify || true)

mkdir -p "$WORKDIR/mount"

echo "Mounting $IMAGE..."
FIFO_1=$(mktemp -u)
mkfifo "$FIFO_1"
$SFLL -f $SFLL_EXTRA_ARGS -o notify_pipe="$FIFO_1" "$IMAGE" "$WORKDIR/mount" >"$WORKDIR/squashfs_ll.log" 2>&1 &
if [ "x$wait_sleeping" = xyes ]; then
    sleep 5
fi
STATUS=$(head -c1 "$FIFO_1")
if [ "$STATUS" != "s" ]; then
    echo "Image did not mount successfully"
    cp "$WORKDIR/squashfs_ll.log" /tmp/squashfs_ll.fio.log
    echo "There may be clues in /tmp/squashfs_ll.fio.log"
    exit 1
fi

echo "FIO tests..."
fio --filename="$WORKDIR/mount/fio1" --direct=1 --rw=randread --ioengine=libaio --bs=512 --iodepth=16 --numjobs=4 --name=j1 --minimal --output=/dev/null --runtime 30
fio --filename="$WORKDIR/mount/fio2" --rw=randread --ioengine=libaio --bs=4k --iodepth=16 --numjobs=4 --name=j2 --minimal --output=/dev/null --runtime 30
fio --filename="$WORKDIR/mount/fio3" --rw=randread --ioengine=psync --bs=128k --name=j3 --minimal --output=/dev/null --runtime 30

echo "Unmounting..."
sq_umount "$WORKDIR/mount"

echo "Success."
exit 0
