# Oryginalna treść zadania

## Zasady

1. Projekt jest realizowany w zespołach 4-osobowych.
2. W kodach nie można używać obiektów.
3. Na jedną osobę w zespole przypada jedno narzędzie programowania równoległego i rozproszonego (np. tablice rozproszone, wątki współbieżne, procesy współbieżne, zdalne wywołania, przesyłanie komunikatów, kanały, GPGPU, schedulery klastrowe i gridowe);
4. Testy mają być przeprowadzone dla zadań różnej wielkości, dla różnej liczby rdzeni (procesów/wątków), do obliczeń sekwencyjnych trwających maksymalnie 2 minuty.
5. Całe zadanie jest podzielone na 2 części, każda po 20 punktów maksymalnie.
6. Wszystkie wersje równoległe mają pochodzić od tej samej wersji sekwencyjnej.
7. W algorytmach sekwencyjnych stosować kryterium zbieżności Cauchy'ego (norma różnicy między kolejnymi przybliżeniami jest wystarczająco mała).
8. Zawsze należy sprawdzać poprawność rozwiązań końcowych (liczyć normę residuum, np. przy faktoryzacji LU macierzy A wartość ∥A − LU∥; stosować dla wektorów normę euklidesową, dla macierzy normę Frobeniusa).
9. Po każdej części musi być napisane sprawozdanie, dostarczone prowadzącemu w wersji elektronicznej mailem wraz z kodami źródłowymi programów; należy w nim m.in. podawać przyspieszenia według definicji z wykładu

   S(n, p) = T(n, 1) / T(n, p),

   w tabeli i na wykresach w funkcji liczby procesów/wątków, odrębne krzywe dla różnych n.
10. Za opóźnienie przy oddawaniu projektu będzie obniżana ocena z danej części o 2 punkty za każdy tydzień, aż do połowy punktów z danej części plus 1 (trzeba ich zdobyć z samego projektu minimum 21).

## Etap I (do 8 XII 2026)

- napisanie wersji sekwencyjnej kodu;
- zrównoleglenie przy użyciu tablic rozproszonych (jeśli są), wątków lub procesów współbieżnych (wybrać 2 dostępne narzędzia);
- język domyślny projektu to C; można też korzystać z języków nowej generacji (Chapel, Python, Julia, Rust, Go, Kotlin itp.), ale pisząc programy proceduralnie, nie obiektowo (chodzi o prosty interfejs ułatwiający prowadzącemu analizę kodu).

## Etap II (do 12 I 2027)

- zrównoleglenie wykorzystujące komunikaty, zdalne wywołania, GPGPU lub schedulery klastrowe i gridowe (wybrać 2 dostępne narzędzia);
- możliwe schedulery klastrowe i gridowe to np.: Slurm, HTCondor, Kubernetes, SAGA, PBS Pro, Son of Grid Engine, ARC (NorduGrid), Celery, OpenShift.
