#!/usr/bin/env bash
# Seria pomiarów: dla każdego n, powtórzenia i p uruchamia wszystkie zbudowane wersje.
# Wyniki dopisuje do results/<wersja>.csv, opis maszyny zapisuje do results/machine.txt.
#
# Użycie (z katalogu głównego repo, po `make`):
#   tools/bench.sh
#   SIZES="20 22 24" PROCS="1 2 4" RUNS=3 tools/bench.sh
#
# Zmienne:
#   SIZES    wartości log2_n          (domyślnie: 20 22 24 26 27)
#   PROCS    liczby procesów/wątków p (domyślnie: 1 2 4 8)
#   RUNS     liczba powtórzeń         (domyślnie: 5)
#   SEED     ziarno danych            (domyślnie: 1)
#   VERSIONS wersje równoległe        (domyślnie: proc omp, pomija niezbudowane)

set -u
cd "$(dirname "$0")/.." || exit 1

SIZES=${SIZES:-"20 22 24 26 27"}
PROCS=${PROCS:-"1 2 4 8"}
RUNS=${RUNS:-5}
SEED=${SEED:-1}
VERSIONS=${VERSIONS:-"proc omp"}

if [ ! -x bin/bitonic_seq ]; then
    echo "brak bin/bitonic_seq - uruchom najpierw make" >&2
    exit 1
fi

par=""
for v in $VERSIONS; do
    if [ -x "bin/bitonic_$v" ]; then
        par="$par $v"
    else
        echo "pomijam $v (brak bin/bitonic_$v)" >&2
    fi
done

mkdir -p results
for v in seq $par; do
    if [ -s "results/$v.csv" ]; then
        echo "uwaga: results/$v.csv już istnieje - nowe wiersze zostaną dopisane" \
             "(plot.py policzy medianę ze wszystkich; usuń stare pliki dla czystej serii)" >&2
    fi
done
{
    echo "date: $(date -u +%Y-%m-%dT%H:%M:%SZ)"
    echo "sizes: $SIZES | procs: $PROCS | runs: $RUNS | seed: $SEED | versions: seq$par"
    echo
    lscpu 2>/dev/null
    echo
    free -h 2>/dev/null
    echo
    gcc --version 2>/dev/null | head -1
    grep -E '^CFLAGS' Makefile
} > results/machine.txt

fails=0
# Powtórzenia w pętli zewnętrznej: chwilowe zakłócenia rozkładają się na wszystkie p.
for k in $SIZES; do
    for r in $(seq 1 "$RUNS"); do
        echo "== n=2^$k run=$r: seq"
        bin/bitonic_seq "$k" 1 "$SEED" results/seq.csv "$r" | grep -E 'time_s|status' | tr '\n' ' '
        [ "${PIPESTATUS[0]}" -eq 0 ] || fails=$((fails + 1))
        echo
        for v in $par; do
            for p in $PROCS; do
                [ $((1 << k)) -lt "$p" ] && continue
                echo "== n=2^$k run=$r: $v p=$p"
                "bin/bitonic_$v" "$k" "$p" "$SEED" "results/$v.csv" "$r" | grep -E 'time_s|status' | tr '\n' ' '
                [ "${PIPESTATUS[0]}" -eq 0 ] || fails=$((fails + 1))
                echo
            done
        done
    done
done

echo "koniec, nieudanych przebiegów: $fails"
[ "$fails" -eq 0 ]
