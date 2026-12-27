#!/bin/sh
exec "$(dirname "$0")/fio.sh" -s "$@"
