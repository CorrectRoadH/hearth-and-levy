#!/bin/sh
exec "$(dirname "$(readlink -f "$0")")/HearthAndLevy" --screen town --map muster --seed 913 --paused "$@"
