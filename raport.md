# PORR - Zadanie 16: Sortowanie bitoniczne (Etap I)

**Zespół: Aleksander Stanoch, Sebastian Abramowski, Jakub Jażdżyk, Michał Grochowski**

## 1. Algorytm

### 1.1 Wersja sekwencyjna

Sortowanie bitoniczne to algorytm sortowania o złożoności O(n log² n). Ponieważ algorytm wielokrotnie dzieli ciąg na połowy, liczba elementów musi być potęgą dwójki. Jego dużą zaletą jest to, że wiele porównań jest od siebie niezależnych i można je wykonywać jednocześnie, dlatego dobrze nadaje się do zrównoleglenia.

Podstawową operacją algorytmu jest scalanie bitoniczne, czyli sortowanie takiego ciągu bitonicznego, który najpierw rośnie, a potem maleje. W pierwszym kroku porównujemy każdy element pierwszej połowy ciągu z elementem odległym o n/2, czyli a[i] z a[i + n/2] dla i = 0, 1, …, n/2 − 1, i jeśli stoją w złej kolejności, zamieniamy je miejscami (compare-and-swap). Po tym kroku ciąg nie jest jeszcze posortowany, ale wszystkie mniejsze elementy są w lewej połowie, a większe w prawej, i każdą połowę można dalej sortować tą samą metodą. W kolejnym kroku robimy to samo w każdej połowie osobno z odległością n/4, potem w każdej ćwiartce z odległością n/8, aż do porównania sąsiednich elementów z odległością 1. Wtedy cały ciąg jest posortowany.

Dowolne dane zwykle nie tworzą ciągu bitonicznego, dlatego algorytm buduje takie ciągi sam, zaczynając od najkrótszych fragmentów. Najpierw sortuje pary elementów na przemian rosnąco i malejąco. Para rosnąca i para malejąca tworzą razem ciąg bitoniczny, który scalanie bitoniczne zamienia w posortowaną czwórkę. Czwórki również są na przemian rosnące i malejące, więc w ten sam sposób powstają z nich ósemki, a z ósemek coraz dłuższe fragmenty. Ostatnie scalenie obejmuje całą tablicę i sortuje ją rosnąco.

Algorytm zwykle implementuje się rekurencyjnie, ale w naszej implementacji robimy to iteracyjnie, za pomocą trzech zagnieżdżonych pętli.

### 1.2 Schemat równoległy (wspólny dla obu wersji)

W wersji równoległej stosujemy wariant blokowy: zamiast dwóch pojedynczych liczb w każdym kroku spotykają się dwa całe bloki liczb, a zamiast compare-and-swap wykonywana jest operacja compare-split. Dzięki temu wątki lub procesy synchronizują się tylko w kilku krokach compare-split, a nie w każdym z dziesiątek lub setek kroków na pojedynczych liczbach, co daje większe przyspieszenie.

1. Tablicę dzielimy na p równych bloków (p też jest potęgą dwójki), po jednym na wątek lub proces.
2. Każdy niezależnie sortuje swój blok wersją sekwencyjną.
3. Następnie wykonujemy kilka kroków compare-split. W każdym kroku bloki łączą się w pary, dobierane w tych samych pętlach co pary liczb w wersji sekwencyjnej. Każdy wątek lub proces scala swój blok z blokiem partnera w jeden posortowany ciąg. Jeden z pary zapisuje do prywatnego bufora pierwszą połowę tego ciągu, czyli mniejsze elementy, a drugi drugą połowę, czyli większe. Potem każdy kopiuje bufor do swojego bloku.
4. Wątki lub procesy synchronizują się barierami, czyli miejscami, w których każdy czeka na pozostałych. Bariery stoją w trzech miejscach: po sortowaniu lokalnym, żeby wszystkie bloki były posortowane przed pierwszym odczytem, a w każdym kroku compare-split po odczycie bloku partnera, żeby nikt nie zmienił bloku, który partner jeszcze czyta, oraz po zapisie wyniku do własnego bloku, żeby przed następnym krokiem wszystkie bloki były zaktualizowane.

Obie wersje równoległe korzystają z tej samej implementacji sortowania sekwencyjnego (`bitonic_sort_seq`) i tych samych funkcji pomocniczych, a różnią się jedynie sposobem uruchamiania wątków lub procesów, współdzielenia pamięci oraz implementacją barier.

## 2. Poprawność

Każdy wynik sprawdzamy dwoma testami. Czas sprawdzania nie jest wliczany do pomiarów.

- **Kryterium Cauchy'ego.** Sprawdzamy, czy kolejny krok algorytmu nie zmienia już wyniku. Na kopii posortowanej tablicy wykonujemy jeszcze jedno scalanie bitoniczne i liczymy normę euklidesową różnicy między tablicą przed i po tym scalaniu. Test jest zaliczony, gdy norma wynosi 0, czyli dodatkowe scalanie nie przestawiło żadnego elementu.
- **Norma residuum.** Porównujemy nasz wynik z wynikiem sprawdzonej funkcji bibliotecznej. Kopię danych wejściowych sortujemy funkcją `qsort` i liczymy normę euklidesową różnicy między jej wynikiem a naszym, element po elemencie. Test jest zaliczony, gdy norma wynosi 0, czyli oba wyniki są identyczne. Dla tablic większych niż 2^25 elementów, żeby oszczędzić pamięć i czas, zamiast `qsort` sprawdzamy, czy każda liczba jest nie większa od następnej i czy suma kontrolna wyniku (suma i XOR zapisów bitowych wszystkich liczb) jest taka sama jak danych wejściowych (test przybliżony).

Drugi test jest dokładniejszy, bo sprawdza zarówno kolejność, jak i to, czy w wyniku są te same liczby co na wejściu. Przebieg jest poprawny, gdy oba testy są zaliczone i wszystkie wątki lub procesy zakończyły pracę bez błędu. Wszystkie przebiegi pomiarowe były poprawne.

<div style="page-break-after: always;"></div>

## 3. Wersja równoległa 1 – wątki (OpenMP)

Wersja na wątkach korzysta z OpenMP. Wątki tworzy dyrektywa `#pragma omp parallel`, a do synchronizacji służy `#pragma omp barrier`. Kod tej wersji znajduje się w pliku `src/omp/bitonic_omp.c`.

- **Pamięć.** Wątki działają w jednej przestrzeni adresowej procesu, dlatego tablicę alokujemy zwykłym `malloc` i wszystkie wątki widzą ją bez żadnych dodatkowych mechanizmów. Każdy wątek ma własny bufor, alokowany zwykłym `malloc`, w którym przechowuje wynik compare-split.
- **Bariera.** Używamy `#pragma omp barrier` w tych samych trzech miejscach co w schemacie z punktu 1.2. Na końcu bloku `#pragma omp parallel` OpenMP automatycznie czeka na wszystkie wątki, więc program przechodzi dalej dopiero wtedy, gdy każdy wątek skończył pracę.
- **Tworzenie wątków.** Dyrektywa `#pragma omp parallel num_threads(p)` uruchamia p wątków. Numer wątku (`omp_get_thread_num()`) wyznacza jego blok w tablicy oraz partnerów w kolejnych krokach compare-split. Działa to tak samo jak numer procesu w wersji na procesach. Wywołanie `omp_set_dynamic(0)` zabrania bibliotece samodzielnego zmniejszania liczby wątków. Dodatkowo program sprawdza, czy faktycznie uruchomiono p wątków. Jeśli tak nie jest, wszystkie wątki zgodnie pomijają pracę, a przebieg jest oznaczany jako niepoprawny.
- **Obsługa błędów.** Wątek, który przerwałby pracę przed barierą, zablokowałby pozostałe, dlatego błąd alokacji bufora jest zapisywany we wspólnej zmiennej (`#pragma omp atomic write`), a po pierwszej barierze wszystkie wątki ją odczytują i razem kończą pracę. W takim przypadku przebieg jest oznaczany jako niepoprawny.
- **Pomiar czasu.** Mierzony czas obejmuje uruchomienie wątków, sortowanie lokalne bloków, wszystkie kroki compare-split i oczekiwanie na zakończenie wszystkich wątków. Nie obejmuje generowania danych ani sprawdzania wyniku.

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

- **Maszyna.** AMD Ryzen 7 7700: 8 rdzeni fizycznych, 16 wątków sprzętowych (SMT), pamięć podręczna L2 1 MB na rdzeń, wspólna L3 32 MB. System Ubuntu 24.04 w WSL2 (jądro 5.15, Windows 11), 15 GB pamięci RAM dostępnej dla WSL.
- **Kompilacja.** gcc 13.3, flagi `-std=c11 -O2 -falign-functions=64 -Wall -Wextra` (dla OpenMP dodatkowo `-fopenmp`, dla procesów `-pthread`). Flaga `-falign-functions=64` sprawia, że funkcja sortująca zaczyna się w każdym programie w tym samym miejscu względem linii pamięci podręcznej. Bez niej sam układ kodu zmieniał czas tej samej funkcji o około 13%, co fałszowało przyspieszenie.
- **Rozmiary zadania.** n = 2^10, 2^12, …, 2^26, 2^27 i 2^28 liczb typu `double`, czyli od 8 KB do 2 GB. Rozmiar 2^28 to największy, dla którego wersja sekwencyjna mieści się w limicie 2 minut (101 s). Dla 2^29 czas wzrósłby do około 3,5–4 minut.
- **Liczba wątków lub procesów.** p = 1, 2, 4, 8 i 16.
- **Powtórzenia.** Każdy pomiar powtarzamy 10 razy dla n ≤ 2^18, 5 razy dla 2^20–2^26 i 3 razy dla 2^27 i 2^28. W tabelach podajemy medianę, bo jest odporna na pojedyncze zakłócenia od innych procesów systemu. Pomiary wykonujemy po kolei. Najpierw mierzymy raz wersję sekwencyjną oraz obie wersje równoległe dla każdej wartości p, a potem cały ten zestaw powtarzamy. Powtórzenia jednej wersji nie następują więc bezpośrednio po sobie, dzięki czemu chwilowe spowolnienie komputera psuje najwyżej po jednym pomiarze kilku wersji, a taki pojedynczy pomiar praktycznie nie wpływa na medianę. Dane wejściowe są generowane z tym samym ziarnem (seed = 1), więc wszystkie wersje sortują identyczną tablicę.
- **Przyspieszenie.** S(n, p) = T(n, 1) / T(n, p), gdzie za T(n, 1) przyjmujemy medianę czasu wersji sekwencyjnej (`bitonic_seq`), a nie wersji równoległej uruchomionej z p = 1. Dzięki temu przyspieszenie uwzględnia też koszt samego zrównoleglenia, czyli tworzenie wątków lub procesów i bariery. Ten koszt widać w kolumnie p = 1. Przyspieszenie bliskie 1 w tej kolumnie oznacza, że wersja równoległa uruchomiona na jednym wątku lub procesie działa podobnie szybko jak sekwencyjna. Wydajność liczymy jako E(n, p) = S(n, p) / p. Mówi ona, jaką część przyspieszenia idealnego osiągamy.
- **Poprawność.** Wszystkie 836 przebiegów (76 sekwencyjnych, po 380 dla OpenMP i procesów) przeszło oba testy z punktu 2.

<div style="page-break-after: always;"></div>

### 5.2 Tabele przyspieszeń

Kolumna `T_seq` zawiera medianę czasu wersji sekwencyjnej. Kolumny od p = 1 do p = 16 zawierają medianę czasu wersji równoległej, a w nawiasie przyspieszenie S(n, p). Kolumna `jedn.` podaje jednostkę czasu w danym wierszu.

**Tabela 1.** Wersja na wątkach (OpenMP).

| n    | jedn. | T_seq | p = 1            | p = 2            | p = 4            | p = 8            | p = 16           |
| ---- | ----- | ----- | ---------------- | ---------------- | ---------------- | ---------------- | ---------------- |
| 2^10 | ms    | 0.070 | 0.071 (**0.99**) | 0.105 (**0.66**) | 0.219 (**0.32**) | 0.521 (**0.13**) | 3.81 (**0.02**)  |
| 2^12 | ms    | 0.356 | 0.335 (**1.06**) | 0.293 (**1.22**) | 0.303 (**1.18**) | 0.627 (**0.57**) | 4.03 (**0.09**)  |
| 2^14 | ms    | 1.80  | 1.78 (**1.01**)  | 0.966 (**1.86**) | 0.665 (**2.71**) | 0.764 (**2.36**) | 4.80 (**0.38**)  |
| 2^16 | ms    | 8.81  | 8.58 (**1.03**)  | 4.31 (**2.04**)  | 2.49 (**3.53**)  | 1.86 (**4.73**)  | 4.15 (**2.12**)  |
| 2^18 | ms    | 40.6  | 40.4 (**1.00**)  | 20.1 (**2.02**)  | 10.4 (**3.91**)  | 7.18 (**5.66**)  | 6.89 (**5.89**)  |
| 2^20 | ms    | 192.9 | 190.0 (**1.01**) | 92.0 (**2.10**)  | 46.0 (**4.19**)  | 32.6 (**5.92**)  | 27.3 (**7.08**)  |
| 2^22 | ms    | 948.4 | 940.4 (**1.01**) | 460.4 (**2.06**) | 253.3 (**3.74**) | 141.4 (**6.71**) | 120.3 (**7.88**) |
| 2^24 | s     | 4.60  | 4.55 (**1.01**)  | 2.39 (**1.93**)  | 1.44 (**3.19**)  | 1.17 (**3.93**)  | 1.08 (**4.26**)  |
| 2^26 | s     | 20.9  | 20.8 (**1.00**)  | 11.0 (**1.90**)  | 6.95 (**3.01**)  | 5.57 (**3.75**)  | 5.28 (**3.96**)  |
| 2^27 | s     | 45.1  | 45.2 (**1.00**)  | 23.8 (**1.90**)  | 14.9 (**3.02**)  | 12.2 (**3.70**)  | 11.6 (**3.88**)  |
| 2^28 | s     | 101.1 | 101.2 (**1.00**) | 52.2 (**1.94**)  | 32.7 (**3.09**)  | 27.4 (**3.69**)  | 25.2 (**4.01**)  |

**Tabela 2.** Wersja na procesach (`fork` + pamięć współdzielona).

| n    | jedn. | T_seq | p = 1            | p = 2            | p = 4            | p = 8            | p = 16           |
| ---- | ----- | ----- | ---------------- | ---------------- | ---------------- | ---------------- | ---------------- |
| 2^10 | ms    | 0.070 | 0.069 (**1.01**) | 0.246 (**0.28**) | 0.552 (**0.13**) | 1.72 (**0.04**)  | 4.98 (**0.01**)  |
| 2^12 | ms    | 0.356 | 0.342 (**1.04**) | 0.353 (**1.01**) | 0.646 (**0.55**) | 1.65 (**0.22**)  | 4.74 (**0.07**)  |
| 2^14 | ms    | 1.80  | 1.87 (**0.96**)  | 1.24 (**1.46**)  | 1.10 (**1.63**)  | 2.03 (**0.89**)  | 4.99 (**0.36**)  |
| 2^16 | ms    | 8.81  | 8.63 (**1.02**)  | 4.57 (**1.93**)  | 2.92 (**3.02**)  | 3.15 (**2.80**)  | 5.60 (**1.57**)  |
| 2^18 | ms    | 40.6  | 40.7 (**1.00**)  | 20.2 (**2.01**)  | 10.8 (**3.77**)  | 8.54 (**4.75**)  | 9.39 (**4.32**)  |
| 2^20 | ms    | 192.9 | 189.3 (**1.02**) | 93.3 (**2.07**)  | 47.0 (**4.11**)  | 31.6 (**6.10**)  | 22.6 (**8.53**)  |
| 2^22 | ms    | 948.4 | 971.5 (**0.98**) | 483.0 (**1.96**) | 248.1 (**3.82**) | 146.1 (**6.49**) | 110.8 (**8.56**) |
| 2^24 | s     | 4.60  | 4.69 (**0.98**)  | 2.51 (**1.83**)  | 1.58 (**2.92**)  | 1.17 (**3.94**)  | 1.04 (**4.41**)  |
| 2^26 | s     | 20.9  | 21.6 (**0.97**)  | 11.4 (**1.83**)  | 7.15 (**2.92**)  | 5.78 (**3.62**)  | 5.37 (**3.89**)  |
| 2^27 | s     | 45.1  | 45.9 (**0.98**)  | 24.1 (**1.87**)  | 15.3 (**2.95**)  | 12.3 (**3.66**)  | 11.7 (**3.87**)  |
| 2^28 | s     | 101.1 | 102.7 (**0.98**) | 53.2 (**1.90**)  | 33.4 (**3.02**)  | 26.9 (**3.76**)  | 25.5 (**3.96**)  |

<div style="page-break-after: always;"></div>

### 5.3 Wykresy

**Rysunek 1.** Przyspieszenie S(n, p) w funkcji liczby wątków lub procesów p dla czterech reprezentatywnych rozmiarów zadania. Linia przerywana oznacza przyspieszenie idealne S = p.

<img src="results/final-7700/plots/speedup_report.png" alt="Przyspieszenie S(n, p) dla OpenMP i procesów" style="width: 94%; display: block; margin: 0 auto;">

**Rysunek 2.** Przyspieszenie i wydajność wersji na wątkach (OpenMP), osobna krzywa dla każdego n.

![OpenMP: S(p) i E(p) dla wszystkich n](results/final-7700/plots/omp_speedup.png)

**Rysunek 3.** Przyspieszenie i wydajność wersji na procesach, osobna krzywa dla każdego n.

![Procesy: S(p) i E(p) dla wszystkich n](results/final-7700/plots/proc_speedup.png)

<div style="page-break-after: always;"></div>

## 6. Wnioski

**Duże zadania (n ≥ 2^24, od 128 MB).** Obie wersje osiągają przyspieszenie około 1,9 dla p = 2, około 3 dla p = 4, około 3,7 dla p = 8 i około 4 dla p = 16 (dla n = 2^28 czas spada ze 101 s do 25 s). Przyspieszenie nie rośnie liniowo z p z dwóch powodów:

- **Przepustowość pamięci.** Tablica jest wielokrotnie większa niż pamięć podręczna procesora, a sortowanie bitoniczne wiele razy przechodzi po całej tablicy. Kroki compare-split dodatkowo zapisują wynik do bufora pomocniczego i kopiują go z powrotem do bloku, co jeszcze bardziej obciąża pamięć. Program jest więc prawdopodobnie ograniczony głównie szybkością pamięci RAM, a nie mocą obliczeniową rdzeni. Przepustowość pamięci RAM jest wspólna dla wszystkich rdzeni, więc im więcej z nich pracuje, tym mniejszą jej część dostaje każdy z nich i kolejne wątki lub procesy coraz mniej przyspieszają obliczenia. Widać to już przy p = 4, gdzie wydajność spada do około 0,75.
- **Liczba rdzeni.** Procesor ma 8 rdzeni fizycznych. Przy p = 16 dwa wątki lub procesy dzielą jeden rdzeń (SMT), co przy programie ograniczonym pamięcią prawie nic nie daje: przejście z p = 8 na p = 16 skraca czas tylko o 5–11%.

**Średnie zadania (n = 2^18–2^22, od 2 MB do 32 MB).** Tutaj przyspieszenie jest najwyższe. Przy p = 16 dla n = 2^20 i 2^22 wynosi 7,1–7,9 w wersji OpenMP i 8,5 w wersji na procesach. Cała tablica lub jej większa część mieści się w pamięci podręcznej procesora, więc rdzenie rzadko czekają na pamięć RAM. Dlatego, inaczej niż dla dużych zadań, przejście z p = 8 na p = 16 dla tych rozmiarów nadal wyraźnie skraca czas, o 15–29%, mimo że procesor ma tylko 8 rdzeni fizycznych. Dla n = 2^20 przy p = 2 i p = 4 przyspieszenie przekracza liczbę wątków lub procesów. Wynika to z tego, że wersja równoległa wykonuje trochę mniej pracy niż sekwencyjna. Każdy wątek lub proces sortuje tylko swój blok, a bloki są potem łączone kilkoma szybkimi krokami compare-split, które zastępują ostatnie etapy sieci bitonicznej. Mniejszy blok lepiej mieści się też w pamięci podręcznej.

**Małe zadania (n ≤ 2^16, do 512 KB).** Tutaj zrównoleglenie się nie opłaca albo opłaca się tylko do pewnej liczby wątków lub procesów. Sortowanie tak małej tablicy trwa bardzo krótko, więc uruchomienie wątków lub procesów i synchronizacja barierami stanowią dużą część całego czasu. Ten narzut rośnie z liczbą wątków lub procesów, a dla procesów jest większy niż dla wątków. Dlatego dla n = 2^10 każda wersja równoległa z p ≥ 2 jest wolniejsza od sekwencyjnej. Zrównoleglenie zaczyna się opłacać od n = 2^12 w wersji OpenMP i od n = 2^14 w wersji na procesach, a p = 16 jest szybsze od p = 8 dopiero od n = 2^18 w wersji OpenMP i od n = 2^20 w wersji na procesach. Im większe n, tym więcej wątków lub procesów się opłaca.

**OpenMP a procesy.** Dla dużych n obie wersje są prawie tak samo szybkie, bo wykonują ten sam kod sortowania i są ograniczone tą samą przepustowością pamięci. Wersja na procesach jest zwykle nieznacznie wolniejsza. Różnice między wersjami wynikają głównie z dwóch powodów:

- **Narzut uruchomienia.** Utworzenie procesu funkcją `fork` trwa dłużej niż uruchomienie wątku, bo system musi przygotować dla każdego procesu osobną przestrzeń adresową. Przy małych n ten koszt jest porównywalny z czasem sortowania, dlatego dla n ≤ 2^16 i p = 4 lub 8 wersja na wątkach jest wyraźnie szybsza. Na przykład dla n = 2^16 i p = 8 sortuje w 1,86 ms, a wersja na procesach w 3,15 ms.
- **Pamięć współdzielona.** Wersja na procesach z p = 1 jest dla dużych n o 1,5–3,5% wolniejsza od sekwencyjnej, a wersja OpenMP nie. Główna różnica polega na tym, że tablica leży w pamięci współdzielonej utworzonej przez `mmap`, a nie w zwykłej pamięci z `malloc`. Prawdopodobnie system obsługuje pamięć współdzieloną nieco wolniej niż zwykłą.

**Podsumowanie.** Obie wersje równoległe dają poprawne wyniki dla wszystkich rozmiarów i liczby wątków lub procesów. Dla największego zadania (2^28 liczb, 2 GB) skracają czas sortowania z 101 s do około 25 s (S ≈ 4). Większe przyspieszenie na tej maszynie ogranicza najprawdopodobniej szybkość pamięci RAM. Wskazuje na to fakt, że ten sam program dla tablic mieszczących się w pamięci podręcznej osiąga przy p = 16 przyspieszenie do 8,5. Wybór między wątkami a procesami ma wyraźne znaczenie głównie dla małych zadań, gdzie wątki mają mniejszy narzut uruchomienia. Wątki są też prostsze w użyciu, bo nie wymagają osobnej pamięci współdzielonej ani bariery między procesami.
