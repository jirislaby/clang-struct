#!/usr/bin/bash

set -e

FILE="$1"
DB=`mktemp structs-XXXXXXXXXX.db`
trap "rm -f '$DB'" EXIT
CLANG='clang'

"$CLANG" -fsyntax-only -fplugin=../src/clang-struct/clang-struct-sa.so \
	-fplugin-arg-clang_struct-dbFile="$DB" \
	"$FILE"

SQL=`sed -n 's@.*SQL: @@ p' "$FILE"`
SQLITE=(sqlite3 -batch -noheader -list "$DB")
EXPECT=`sed -n 's@.*EXPECT: @@ p' "$FILE"`

if ! "${SQLITE[@]}" "$SQL" | grep -q "$EXPECT"; then
	echo "EXPECTED: $EXPECT"
	echo "GOT:"
	"${SQLITE[@]}" "$SQL"
	"${SQLITE[@]}" .dump
	exit 1
fi
