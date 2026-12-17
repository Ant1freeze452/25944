#!/bin/bash

case "$1" in
  31|32) ;;
  *) echo "Usage: $0 31|32"; exit 1 ;;
esac

SERVER="./${1}_server"
CLIENT="./${1}_client"

if [ ! -x "$SERVER" ] || [ ! -x "$CLIENT" ]; then
  echo "Compile task $1 first: make -f Makefile_$1"
  exit 1
fi

M=${M:-100}
N=$((2 * M))
i=1
rm -f x.txt y.txt out.txt
while [ $i -le $M ]; do
  echo "xxxx message $i" >> x.txt
  echo "yyyy message $i" >> y.txt
  i=$((i + 1))
done
"$SERVER" > out.txt &
SP=$!
sleep 1
if ! kill -0 "$SP" 2>/dev/null; then
  echo "Server failed to start"
  exit 1
fi
time {
  "$CLIENT" < x.txt &
  "$CLIENT" < y.txt &
  while [ $(( $(wc -l < out.txt) )) -lt $N ]; do :; done
}
kill $SP
wait $SP 2>/dev/null
