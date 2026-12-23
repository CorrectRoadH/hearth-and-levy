#!/bin/sh
exec "$(dirname "$(readlink -f "$0")")/HearthAndLevy" --screen town --map estuary --rivals 3 --seed 913 "$@"
