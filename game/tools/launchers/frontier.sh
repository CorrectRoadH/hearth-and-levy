#!/bin/sh
exec "$(dirname "$(readlink -f "$0")")/HearthAndLevy" --screen town --map frontier --rivals 3 --seed 913 --leader entrust --tax 15 --panel leader "$@"
