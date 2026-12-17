# HANDOFF — jak kontynuować projekt HorrorTemplate (dla Claude na nowym koncie)

Ten plik streszcza wszystko, co wiadomo o projekcie i o sposobie pracy z użytkownikiem, zebrane w poprzednich
rozmowach (2026-12-01 … 2026-12-13). Przeczytaj go razem z `ROADMAP.md` (co jest zrobione) i `CLAUDE.md`
(szczegóły techniczne każdego systemu w C++), zanim zrobisz cokolwiek.

## 1. Projekt i użytkownik

- Gra: first-person horror w stylu **Fears to Fathom**: krótkie epizody, zwykłe miejsca, ludzie, stalker
  w skryptach, filtr VHS.
- Silnik: **Unreal Engine 5.9** (projekt przeniesiony z 5.8 dnia 2026-12-13, od teraz pracujemy na 5.9), C++ + Blueprinty.
- Repo: `C:\Users\harad\Documents\GitHub\HorrorTemplate`.
  - Projekt UE: `HorrorTemplate\HorrorTemplate.uproject`.
  - Kod: `HorrorTemplate\Source\HorrorTemplate\` (foldery AI, Camera, Events, Interaction, Items, Player, Power,
    Story, UI - każdy z Public/Private).
  - Własne pluginy: `HorrorTemplate\Plugins\` (QuestSystem, DialogueSystem, SaveKit).
  - Instrukcje dla edytora: `Docs\*.md`.
  - Zasady i opis systemów: `CLAUDE.md` w katalogu głównym repo.
- Źródła silnika do sprawdzania API: `C:\Program Files\Epic Games\UE_5.9\Engine\Source\Runtime\...`.
- Użytkownik pisze **po polsku** - odpowiadaj po polsku. Tekst w grze (UI, dialogi) jest po angielsku.
- Użytkownik buduje i testuje sam w **Rider**. Prace w edytorze UE wykonuje **Claude Code w Riderze**
  (z unreal-mcp) według plików instrukcji: użytkownik wpisuje tam „Wykonaj instrukcję z Docs/X.md”.
- Lubi:
  - krótkie, konkretne odpowiedzi;
  - pytania z opcją „(Rekomendowane)” przed większym etapem;
  - losowość w AI (bardziej straszna niż wyuczone ścieżki);
  - instrukcje dla Ridera zamiast klikania samemu.

## 2. Cykl pracy (sprawdzony, trzymaj się go)

1. Użytkownik wybiera kolejny etap, zwykle z listy „Jaki jest kolejny krok?”, prezentowanej na podstawie ROADMAP.
2. Przy większym etapie zadaj 2–4 pytania projektowe (AskUserQuestion) z rekomendowaną opcją.
3. Gdy zmiana dotyka więcej niż 2 plików, wyślij najpierw krótki plan (po polsku).
4. Kod:
   - pliki z folderu podłączonego w aplikacji desktop **zawsze świeżo stage'uj** (`device_stage_files`);
   - edytuj kopie u siebie;
   - zapisuj przez `device_commit_files` z `expectedMtimeMs` ze świeżego stage'a;
   - przed zapisem porównaj ze stage'em, bo plik mógł zmienić Claude w Riderze.
5. Każde nowe API silnika **sprawdź grepem w źródłach UE 5.9** (stage'uj potrzebny nagłówek/cpp z katalogu silnika).
   Nie zgaduj sygnatur.
6. Prace w edytorze: napisz `Docs/<Nazwa>_Setup.md` **po angielsku**. Sprawdzony nagłówek:
   - „Work through MCP tools. Don't change C++.”;
   - Config tylko strona Horror Template;
   - nie uruchamiaj ani nie zamykaj edytora;
   - „If something doesn't match, stop and report”;
   - sekcja „What the C++ gives you”, kroki, raport, na końcu „Test (the user, in PIE)”.
7. Zaktualizuj `CLAUDE.md` (po angielsku, technicznie) i `Docs/ROADMAP.md` (po polsku) w repo, a ROADMAP
   także w wiedzy projektu.
   - Statusy: ✅ przetestowane / 🔨 kod gotowy, czeka na test / ❌ do zrobienia.
8. Odpowiedź końcowa po polsku:
   - co zrobione;
   - „Zbuduj w Riderze”;
   - „Wpisz w Riderze: Wykonaj instrukcję z Docs/X.md”;
   - co przetestować.
9. Użytkownik wkleja log błędów builda, wtedy szybko poprawiasz. Odhacz w ROADMAP, gdy napisze „działa”.

## 3. Zasady z CLAUDE.md (najważniejsze)

- Nigdy nie zgaduj API silnika - grep w źródłach UE 5.9.
- Nigdy nie edytuj `.uasset` / `.umap` bezpośrednio.
- Nie uruchamiaj ani nie zamykaj Unreal Editora bez pytania.
- Pytaj przed zmianą `Config/*.ini`. Wyjątek zatwierdzony przez użytkownika: Project Settings → Game →
  **Horror Template** (`UHorrorProjectSettings`, zapis do DefaultGame.ini przez edytor).
- Ignoruj `Binaries/`, `Intermediate/`, `Saved/`, `DerivedDataCache/`, `.idea/`. Nie czytaj `Content/`.
- Plan przed edycją więcej niż 2 plików. Utrzymuj CLAUDE.md na bieżąco - często edytuje go też Claude w Riderze,
  więc zawsze stage'uj świeży i scalaj, nie nadpisuj.

## 4. Pułapki, które już raz wywaliły build albo grę

- **Ostrzeżenia = błędy.** Szczególnie **C4458**: lokalna zmienna lub parametr o nazwie pola klasy.
  - W aktorach i kontrolerach nie nazywaj lokalnych `Character`, `Pawn`, `bHidden`, `Owner`, `Instigator`,
    `Tags`, `World`.
  - **Parametry eventów BP** (BlueprintImplementableEvent) też nie mogą mieć nazw pól klasy, bo kod generowany
    przez UHT je deklaruje. Przykład: `FullText` / `bVoiced` w widgecie dialogu.
  - **Nowe pole w klasie** może zderzyć się z istniejącą lokalną zmienną o tej samej nazwie (tak było z `HeldPose`
    w `UHorrorPhoneComponent`). Przed dodaniem pola przeszukaj .cpp klasy pod kątem tej nazwy.
- `TWeakObjectPtr<UKlasa>` z klasą tylko zadeklarowaną (`class UKlasa;`): przypisanie (`Ptr = X;`) lub `Ptr.Get()`
  w funkcji inline w nagłówku → C2679. Takie settery / gettery pisz w .cpp, który dołącza pełny nagłówek.
- `UNavigationSystemV1::GetCurrent<UNavigationSystemV1>(World)` → C2275; używaj `UNavigationSystemV1::GetCurrent(World)`.
- `FReply` w widgetach wymaga modułu `SlateCore`. Klasa pochodna od widgetu CommonUI wymaga `CommonUI` w Build.cs.
- Tryb wejścia (`SetInputMode`) **przetrwa OpenLevel**: po menu (UI-only) gra nie miała sterowania.
  Kontroler gry ustawia GameOnly w BeginPlay.
- `UGameplayStatics::CreateSound2D` tworzy **dźwięk UI** (gra dalej w pauzie): po utworzeniu ustaw
  `bIsUISound = false`. `PlaySound2D` ma parametr `bIsUISound`.
- Ustawienia gracza są w `GameUserSettings.ini` (GConfig, sekcja `HorrorTemplate.Settings`), **nie w SaveKit**.
  Mają `Sanitize()` i wersję. Widget raz zapisał same zera, a FOV 0 dawał czarny ekran.
- PIE: Esc domyślnie zatrzymuje grę. Użytkownik przemapował Stop na Shift+Esc, żeby testować pauzę.
- Pliki pluginów mają końce linii **CRLF**; pliki gry - LF. Zachowuj to przy zapisie.
- Wiedza projektu: `project_write` z `local_path` wymaga wcześniejszego przeczytania całego pliku. CLAUDE.md
  (~115 KB) jest za duży na odczyt w całości, więc do wiedzy projektu wgrywa go użytkownik ręcznie. Kopia w
  projekcie może być starsza - **źródłem prawdy jest CLAUDE.md w repo**.
- Zmiany w eventach BP: dodanie parametru z wartością domyślną do funkcji BlueprintCallable nie psuje istniejących
  węzłów (tak dodano `Difficulty` do `Start New Game`).

## 5. Stan na 2026-12-13

Wszystko z ROADMAP oznaczone ✅ jest zbudowane i przetestowane przez użytkownika, w tym:
- interakcja, ekwipunek, drzwi, światła i prąd, notatki i dziennik, kryjówki z wychylaniem, hałas;
- stalker (maszyna stanów w C++, trasy z losowością, światło i latarka, poziomy inteligencji, spawn, zapis stanu);
- monolog i napisy, game over;
- menu główne, pauza i ustawienia, poziom trudności;
- dialogi z wyborami (`UHorrorConversationComponent` + `UHorrorDialogueWidget`; test: `BP_TestTalker`
  „Stranger” w `Lvl_StalkerTest`, `DLG_Test`).

Otwarte:
- ✅ **NPC (postacie niewrogie)** - przetestowane 2026-12-13 (`AHorrorNPC`, `BP_NPC_Test` „Neighbour” w
  `Lvl_StalkerTest`, instrukcja `Docs/NPC_Setup.md`). Manekin UE5 na razie.
- ✅ **Telefon, etap 1** - przetestowany 2026-12-13 (`Phone/`, model w `SourceArt/Phone/`, instrukcje
  `Phone_Setup` + `Phone_Fix_1`..`5`). Telefon siedzi na sockecie `PhoneSocket` (`hand_r`), pozy w C++ bez nadpisań w BP.
- ✅ **Telefon, etap 2: Wiadomości** - przetestowane 2026-12-13 (`Docs/Messages_Setup.md`): kontakty, rozmowy SMS
  na grafach dialogu, powiadomienia, zapis; przybliżenie telefonu w aplikacji (Read Pose).
- ✅ **Telefon, etap 3: Aparat + Galeria** - przetestowane 2026-12-13, poprawki (`Camera_Fix_1`) potwierdzone
  2026-12-14: zdjęcia z filtrem i celami fabularnymi, galeria, zapis zdjęć.
- ✅ **Telefon, etap 4: Dziennik + połączenia** - przetestowane 2026-12-14 (`Docs/Phone_Calls_Setup.md`). Wybory użytkownika:
  dziennik w telefonie OBOK klawisza J (ten sam `UJournalComponent`); tylko połączenia PRZYCHODZĄCE, rozmowa na grafie
  dialogu z `bFaceSpeaker = false`, głos lub bełkot, napisy. Setup zrobiony i sprawdzony przez Claude w Riderze.
  Test użytkownika: bannery nachodziły na siebie → `Docs/Phone_Calls_Fix_1.md` (kolejka bannerów w HUD, trigger nie
  restartuje trwającej rozmowy SMS). Fix 1 potwierdzony przez użytkownika 2026-12-14 („Działa!”).
- 🔨 **Dźwięki stalkera i muzyka zagrożenia** - kod i sloty gotowe (`Docs/Stalker_Audio_Setup.md`), użytkownik
  nie ma jeszcze plików dźwiękowych. Gdy je doda, trzeba je podpiąć wg tej instrukcji i przetestować.
- Mapa testowa: `Lvl_StalkerTest`. Główna: `Lvl_FirstPerson`. Menu: `Lvl_MainMenu`.
- „New Game Map” w Horror Template = na razie `Lvl_StalkerTest`.

## 6. Następny krok (NPC i telefon etapy 1-4 zrobione 2026-12-13/14; następny etap z kolejki poniżej - najpierw plan i pytania do użytkownika; opis etapu NPC zostaje dla historii)

Kolejny etap to **postacie niewrogie (NPC)**: oskryptowani ludzie, np.:
- idź do punktu, stój, patrz na gracza, odejdź;
- rozmowa przez istniejący system dialogów.

**Użytkownik wyraźnie prosił, żeby się tu zatrzymać i zapytać, co chce dodać do NPC, zanim powstanie
jakikolwiek kod.** Zacznij od pytania o jego pomysły i potrzeby.

Wskazówki techniczne na ten etap:
- komendy stalkera (`AStalkerAIController`: GoTo, StandStill, trasy, LeaveTo) można wykorzystać, ale NPC nie ma
  wzroku, pościgu ani łapania;
- `BP_TestTalker` (dziecko `AInteractiveObject`, bo MCP nie potrafi dodać interfejsu do BP) pokazuje, jak
  podpiąć rozmowę;
- prawdziwy NPC powinien być klasą C++ z interakcją „Talk” i `UDialogueComponent`.

Dalej w kolejce (z rozmowy 2026-12-12):
1. ✅ Telefon z aplikacjami: etapy 1 (model, TAB, latarka), 2 (Wiadomości), 3 (Aparat + Galeria) i 4 (Dziennik +
   połączenia przychodzące) zrobione 2026-12-13/14.
2. 🔨 Minigierka przy skrzynce z bezpiecznikami: kod 2026-12-14 (kolejność przełączników z notatki, pomyłka =
   hałas dla stalkera + reset, kamera przy skrzynce, Esc bez kary, zapis), czeka na build, `Docs/FuseBox_Minigame_Setup.md`
   i test.
3. Animacje stalkera: zaglądanie, wyciąganie, atak (najpierw wybór modelu postaci).
4. Okna (brak pomysłu na mechanikę - na koniec).
5. Krótki rozdział demo (10–15 min) na prawdziwej mapie, jako test całości.

## 7. Decyzje projektowe (żeby ich nie zmieniać przypadkiem)

- **Zapis:**
  - autosave fabularny (`bAutoSave` na kroku questa) + „Continue” w menu;
  - bez ręcznego zapisu i bez listy slotów;
  - jedna rozgrywka: „New Game” kasuje stary zapis.
- **Menu:**
  - osobna mapa `Lvl_MainMenu`: ciemny pokój, kamera z tagiem `MenuCamera`, VHS;
  - pauza pod Esc; w kryjówce Esc = pauza, a wyjście to E.
- **Ustawienia:**
  - sterowanie i kamera, dźwięk i napisy, obraz;
  - jakość, rozdzielczość, tryb okna, VSync i limit FPS z `UGameUserSettings` silnika.
- **Trudność:** Easy / Normal / Hard przesuwa preset inteligencji stalkera o −1 / 0 / +1. `None` (ręczne
  wartości) bez zmian. Zapisana w metadanych sesji SaveKit.
- **Stalker:**
  - po wczytaniu „ochłonie” (wraca na trasę) i przez 3 s nie ma zmysłów;
  - zespawnowany ze skryptu jest zapisywany (respawn SaveKit).
- **Dialogi:**
  - kamera płynnie na twarz rozmówcy, lekkie rozglądanie kursorem;
  - typewriter, opcjonalny głos na kwestię (automatyczne przejście dalej), „bełkot” bez głosu;
  - odpowiedzi myszką, klawiszami 1–9 i strzałkami/padem;
  - limit czasu z opcją „On Timeout”; Esc = pauza.
- **Muzyka zagrożenia:**
  - napięcie, gdy stalker blisko (≤ 20 m) szuka lub sprawdza;
  - pościg ze stingiem, gra jeszcze 4 s po zgubieniu gracza;
  - cięcie przy złapaniu.

## 8. Instrukcje edytora w repo (`Docs/`)

- **Stalker:** `Stalker_Setup`, `Light_Test_Setup`, `Peek_Tuning`, `Stalker_Audio_Setup`.
- **Menu, ustawienia, trudność:** `Menu_Setup`, `Settings_Widget_Fix`, `Difficulty_Setup`.
- **Monolog i dialogi:** `Monologue_Setup`, `Subtitle_Layout_Fix`, `Dialogue_Setup`.
- **Gracz i kryjówki:** `Crouch_Setup`, `Zoom_Setup`, `Drop_Setup`, `Hiding_Setup`, `Hiding_EntryPoint`.
- **Notatki:** `Notes_Setup`, `NoteData_Setup`.
- **Prąd:** `M_Bulb`, `FuseBox_Minigame_Setup`.
- **NPC i telefon:** `NPC_Setup`, `Phone_Setup`, `Phone_Fix_1`..`Phone_Fix_5`, `Messages_Setup`, `Camera_Setup`,
  `Camera_Fix_1`, `Phone_Calls_Setup`, `Phone_Calls_Fix_1`.
- **Grafika:** `VHS_PostProcess`, `VHS_Fear`.

Każda zaczyna się od listy tego, co daje C++. To dobry wzór dla nowych instrukcji.
