# PORR - Zadanie 16: Sortowanie bitoniczne (Etap I)

**Zespół: Aleksander Stanoch, Sebastian Abramowski, Jakub Jażdżyk, Michał Grochowski**

## 1. Algorytm

### 1.1 Wersja sekwencyjna

Sortowanie bitoniczne to algorytm sortowania o złożoności O(n log² n). Ponieważ algorytm wielokrotnie dzieli ciąg na połowy, liczba elementów musi być potęgą dwójki. Jego dużą zaletą jest to, że wiele porównań jest od siebie niezależnych i można je wykonywać jednocześnie, dlatego dobrze nadaje się do zrównoleglenia.

Algorytm opiera się na takich ciągach bitonicznych, które najpierw rosną, a potem maleją. Ciąg bitoniczny można łatwo posortować. Porównujemy każdy element z elementem odległym o połowę długości ciągu i jeśli stoją w złej kolejności, zamieniamy je miejscami (compare-and-swap). Następnie powtarzamy tę operację, za każdym razem zmniejszając odległość o połowę, aż do 1.

Żeby posortować dowolne dane, algorytm łączy coraz dłuższe posortowane fragmenty. Fragment rosnący, a za nim malejący, tworzą razem ciąg bitoniczny, który można posortować opisaną wyżej metodą. Dlatego algorytm najpierw sortuje pary elementów na przemian rosnąco i malejąco, a następnie scala sąsiednie fragmenty w dwukrotnie dłuższe (pary w czwórki, czwórki w ósemki). Nowe fragmenty też są na przemian rosnące i malejące, a tylko ostatni, obejmujący całą tablicę, jest posortowany rosnąco. W naszej implementacji robimy to iteracyjnie, za pomocą trzech zagnieżdżonych pętli, a nie rekurencyjnie.

### 1.2 Schemat równoległy (wspólny dla obu wersji)

W wersji równoległej stosujemy wariant blokowy: zamiast dwóch pojedynczych liczb w każdym kroku spotykają się dwa całe bloki liczb, a zamiast compare-and-swap wykonywana jest operacja compare-split. Dzięki temu wątki lub procesy synchronizują się tylko w kilku krokach compare-split, a nie w każdym z kilkuset kroków na pojedynczych liczbach, co daje większe przyspieszenie.

1. Tablicę dzielimy na p równych bloków (p też jest potęgą dwójki), po jednym na wątek lub proces.
2. Każdy niezależnie sortuje swój blok wersją sekwencyjną.
3. Następnie wykonujemy kilka kroków compare-split. W każdym kroku bloki łączą się w pary, dobierane w tych samych pętlach co pary liczb w wersji sekwencyjnej. Każdy wątek lub proces scala swój blok z blokiem partnera w jeden posortowany ciąg. Jeden z pary zapisuje do prywatnego bufora pierwszą połowę tego ciągu, czyli mniejsze elementy, a drugi drugą połowę, czyli większe. Potem każdy kopiuje bufor do swojego bloku.
4. Wątki lub procesy synchronizują się barierami, czyli miejscami, w których każdy czeka na pozostałych. Bariery stoją w trzech miejscach: po sortowaniu lokalnym, żeby wszystkie bloki były posortowane przed pierwszym odczytem, a w każdym kroku compare-split po odczycie bloku partnera, żeby nikt nie zmienił bloku, który partner jeszcze czyta, oraz po zapisie wyniku do własnego bloku, żeby przed następnym krokiem wszystkie bloki były zaktualizowane.

Obie wersje równoległe korzystają z tej samej implementacji sortowania sekwencyjnego (`bitonic_sort_seq`) i tych samych funkcji pomocniczych, a różnią się jedynie sposobem uruchamiania wątków lub procesów, współdzielenia pamięci oraz implementacją barier.

## 2. Poprawność

Każdy wynik sprawdzamy dwoma testami. Czas sprawdzania nie jest wliczany do pomiarów.

- **Kryterium Cauchy'ego.** Sprawdzamy, czy kolejny krok algorytmu nie zmienia już wyniku. Na kopii posortowanej tablicy wykonujemy jeszcze jedno scalanie bitoniczne i liczymy normę euklidesową różnicy między tablicą przed i po tym scalaniu. Test jest zaliczony, gdy norma wynosi 0, czyli dodatkowe scalanie nie przestawiło żadnego elementu.
- **Norma residuum.** Porównujemy nasz wynik z wynikiem sprawdzonej funkcji bibliotecznej. Kopię danych wejściowych sortujemy funkcją `qsort` i liczymy normę euklidesową różnicy między jej wynikiem a naszym, element po elemencie. Test jest zaliczony, gdy norma wynosi 0, czyli oba wyniki są identyczne. Dla tablic większych niż 2^25 elementów, żeby oszczędzić pamięć i czas, zamiast `qsort` sprawdzamy, czy każda liczba jest nie większa od następnej i czy suma kontrolna wyniku (suma i XOR zapisów bitowych wszystkich liczb) jest taka sama jak danych wejściowych.

Drugi test jest dokładniejszy, bo sprawdza zarówno kolejność, jak i to, czy w wyniku są te same liczby co na wejściu. Przebieg jest poprawny, gdy oba testy są zaliczone i wszystkie wątki lub procesy zakończyły pracę bez błędu. Wszystkie przebiegi pomiarowe były poprawne.

<div style="page-break-after: always;"></div>

## 3. Wersja równoległa 1 – wątki (OpenMP)

TODO: ...

<div style="page-break-after: always;"></div>

## 4. Wersja równoległa 2 – procesy (`fork` + pamięć współdzielona)

Wersja na procesach korzysta z mechanizmów systemowych POSIX: wspólną pamięć tworzymy funkcją `mmap`, procesy funkcją `fork`, a do synchronizacji używamy bariery z biblioteki pthread. Kod tej wersji znajduje się w pliku `src/proc/bitonic_proc.c`.

- **Pamięć współdzielona.** Po `fork` proces potomny dostaje własną kopię pamięci rodzica, więc tablica zaalokowana przez `malloc` byłaby w każdym procesie osobna. Dlatego tablicę oraz małą strukturę sterującą z barierą i flagą błędu tworzymy jeszcze przed `fork` funkcją `mmap` z flagami `MAP_SHARED | MAP_ANONYMOUS`. Taki obszar nie jest kopiowany, tylko wszystkie procesy korzystają z tych samych danych. Bufor na wynik compare-split nie musi być widoczny dla innych procesów, dlatego każdy proces alokuje go sam zwykłym `malloc`.
- **Bariera.** Używamy bariery `pthread_barrier_t` z atrybutem `PTHREAD_PROCESS_SHARED`, bez którego działałaby tylko między wątkami jednego procesu. Bariera znajduje się we wspólnej pamięci i czeka na wszystkie p procesów.
- **Tworzenie procesów.** Rodzic tworzy w pętli p − 1 procesów potomnych o numerach od 1 do p − 1, a sam pełni rolę procesu numer 0. Numer procesu wyznacza jego blok w tablicy oraz partnerów w kolejnych krokach compare-split. Potomek wykonuje swoją część pracy i kończy się przez `exit`. Rodzic po wykonaniu swojej części czeka na potomków funkcją `waitpid` i sprawdza ich kody wyjścia.
- **Obsługa błędów.** Proces, który przerwałby pracę w połowie, zablokowałby pozostałe w barierze, dlatego błędy obsługujemy tak, żeby wszystkie procesy kończyły się razem. Jeśli nie uda się utworzyć któregoś procesu, rodzic zabija już utworzone procesy sygnałem `SIGKILL` i czeka na ich zakończenie. Jeśli działającemu procesowi nie uda się zaalokować bufora, ustawia on flagę błędu we wspólnej pamięci i mimo to dochodzi do bariery, a po niej wszystkie procesy widzą flagę i kończą pracę. W obu przypadkach przebieg jest oznaczany jako niepoprawny.
- **Pomiar czasu.** Mierzony czas obejmuje tworzenie procesów, sortowanie lokalne bloków, wszystkie kroki compare-split i oczekiwanie na zakończenie potomków. Nie obejmuje generowania danych ani sprawdzania wyniku.

<div style="page-break-after: always;"></div>

## 5. Wyniki

### 5.1 Środowisko i metodyka

TODO: maszyna (CPU, rdzenie fizyczne / logiczne, RAM, system), gcc i flagi – z `results/machine.txt`.

TODO: rozmiary n = 2^20, 2^22, 2^24, 2^26, 2^27 (seq ≈ 2 min), liczby p = 1, 2, 4, 8, 16, liczba powtórzeń, mediana. pewnie trzeba dodać testy dla małych n

TODO: definicja przyspieszenia S(n, p) = T(n, 1) / T(n, p) (napisać, czy T(n, 1) to wersja sekwencyjna, czy p = 1).

### 5.2 Tabele przyspieszeń

TODO: tabela czasów i S(n, p) – OpenMP.

TODO: tabela czasów i S(n, p) – procesy.

### 5.3 Wykresy

TODO: wykres S w funkcji p, osobna krzywa dla każdego n – OpenMP.

TODO: wykres S w funkcji p, osobna krzywa dla każdego n – procesy.

<div style="page-break-after: always;"></div>

## 6. Wnioski

TODO: jakie przyspieszenie osiągamy dla dużego n i dlaczego nie rośnie liniowo z p (np. przepustowość pamięci, liczba rdzeni).

TODO: małe n – narzut tworzenia wątków / procesów.

TODO: porównanie OpenMP vs procesy.

TODO: krótkie podsumowanie.
