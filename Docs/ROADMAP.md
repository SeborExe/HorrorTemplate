# Roadmapa mechanik — HorrorTemplate (styl Fears to Fathom)

Stan na 2026-12-07. Legenda: ✅ gotowe · 🔨 kod napisany, czeka na build/test · 🔌 jest w pluginie, brakuje podpięcia do gry · ❌ do zrobienia

Plik żyje w repo jako `Docs/ROADMAP.md` (czyta go Claude Code w Riderze) i jako kopia w Projekcie
„Horrt Template UE5”. Po skończeniu punktu odhacz go w obu miejscach.

## Co już jest

- **Gra (C++)**: FP pawn ze sprintem, interakcja + oglądanie + podnoszenie, ekwipunek na dwie ręce
  (trzyma aktory, stan przedmiotów przetrwa), latarka z baterią i migotaniem, klucze/zamki
  (`AInteractiveObject` + GameplayTag, `BP_Key` + `BP_Door`), outline, HUD (`UHorrorHUDWidget`), pozy
  trzymania przedmiotów (`UHorrorPlayerAnimInstance`).
- **Post-process**: filtr VHS (`M_PP_VHS`, opis w `Docs/VHS_PostProcess.md`) + outline.
- **Pluginy w `HorrorTemplate/Plugins/`**:
  - **QuestSystem 1.1** — questy jako graf kroków z gałęziami (Fail / powrót), cele (Single Event, Counter,
    Have Amount, Has Granted Tags, Custom BP), **przyznawane tagi stanu świata** (`GrantTag` / `HasGrantedTag`),
    `QuestTriggerVolume` („dojdź do miejsca”), `QuestMarkerComponent`, `FQuestView` dla UI, zapis
    (`ExportSaveData` / `SerializeQuestState`), komendy `Quest.*` w konsoli.
  - **DialogueSystem** — dialogi jako graf (Line / Option / Branch), warunki na tagach (`IDialogueStateProvider`)
    i w BP, akcje w opcjach (`UDialogueAction`), widget CommonUI, efekt maszyny do pisania. Wymaga CommonUI.
  - **SaveKit** — sloty, autosave, miniatury, zapis leveli / World Partition, respawn aktorów runtime,
    interfejs `ISaveKitSaveable` (pola `SaveGame` zapisywane automatycznie) i `FSaveKitActorRef`.

## Faza 0: podpięcie pluginów (najpierw, mało pracy)

- ✅ `QuestSystem`, `DialogueSystem`, `SaveKit` w `PublicDependencyModuleNames`, folder `Story/` (build OK 2026-12-07).
- ✅ `UQuestManagerComponent` jako komponent C++ na `AHorrorMainPlayerController` (`QuestManager`).
- ✅ `QuestDatabase` + pierwsze questy. Ustawienia: Project Settings → **Game** → Quest System.
- ✅ Zdarzenia z gry (natywne tagi w `Story/HorrorGameplayTags.h`):
  `Event.Item.PickedUp` (kontekst: `ItemTag`), `Event.Interact.Used` / `.Unlocked` / `.Denied`
  (kontekst: `InteractableTag` na `AInteractiveObject`, np. `Object.Door.Basement`).
- ✅ `IDialogueStateProvider` na kontrolerze: tagi przyznane przez questy + `ItemTag` trzymanych przedmiotów.
- ✅ Akcje dialogu (`Story/StoryDialogueActions.h`): Grant Story Tags, Report Quest Event, Start Quest.
- ✅ HUD: `Quests Changed (ActiveQuests)` w `UHorrorHUDWidget`, `WBP_QuestView` pokazuje śledzony quest i cele.
- ✅ SaveKit (build i test 2026-12-07):
  - przedmioty: pola `SaveGame` (latarka: bateria + włączona), leżące w świecie zapisuje SaveKit z transformem;
  - ekwipunek zapisuje swoje przedmioty sam (klasa + ręka + pola `SaveGame`) i odtwarza je przy wczytaniu,
    podniesiony przedmiot z levelu zostaje zapamiętany jako zniszczony;
  - `AInteractiveObject`: `bUnlocked` + zmienne BP oznaczone `SaveGame`, event **State Restored**;
  - dziennik questów (`UHorrorQuestManagerComponent`): cały stan questów i flag fabuły;
  - kontroler (obrót kamery) i pawn (pozycja), sesja zapisu startuje sama, gdy brak menu;
  - `UHorrorSaveLibrary` QuickSave / QuickLoad + konsola `Horror.Save`, `Horror.Load`.

## Faza 1: skryptowanie zdarzeń

- ✅ Flagi fabuły → tagi przyznawane przez QuestSystem (zapisywane).
- ✅ Cele / zadania („Wynieś śmieci”, „Zamknij drzwi”) → QuestSystem, lista na HUD (`WBP_QuestView`).
- ✅ Trigger „dojdź do miejsca” → `QuestTriggerVolume`.
- ❌ Ogólny trigger zdarzeń niezależny od questów (odpala jumpscare, dźwięk, sekwencję; warunek na tag).
  `QuestTriggerVolume` tylko raportuje zdarzenie do questów.
- ❌ Blokada sterowania na czas scenek, fade in/out, przeskok czasu („idziesz spać”).

## Faza 2: kamera i odczucia

- ✅ Camera shake na życzenie: presety Impact / Rumble / Fear (pętla), `UHorrorCameraLibrary` Play /
  Play At Location / Stop + globalna intensywność (pod ustawienia), akcja dialogu Play Camera Shake.
- ✅ Wymuszone spojrzenie: `UForcedLookComponent` na kontrolerze, węzły Force Look At Location / Component,
  Stop Forced Look; płynny obrót, przytrzymanie, blokada rozglądania i ruchu.
- 🔨 Head bob + kroki (2026-12-07, czeka na build): `UHeadBobComponent` na pawnie — kołysanie zależne od
  prędkości (chód / sprint), ugięcie przy lądowaniu, kroki w rytm kołysania z dźwiękiem wg Physical Material,
  event On Footstep (pod hałas dla AI).
- ✅ Aktor jumpscare: `AJumpscareActor` w `Events/` — trigger box lub wywołanie
  z BP, warunki na flagach fabuły, opóźnienie, pokazanie meshy, dźwięk, shake, wymuszone spojrzenie,
  eventy Jumpscare Started / Ended, zdarzenie `Event.Scare.Triggered` do questów, zapis „już był”.
- ✅ Filtr VHS (`M_PP_VHS`).
- 🔨 Strach (2026-12-07, zbudowane; czeka na test w PIE): `UFearComponent` na pawnie — poziom bazowy (fabuła,
  zapisywany) + skoki (jumpscare: Fear Amount) opadające z czasem; post-process (winieta, aberracja, ziarno,
  desaturacja), parametr `Fear` w `MPC_Horror` czytany przez `M_PP_VHS` (podpięte wg `Docs/VHS_Fear.md`: mocniejszy
  jitter / tearing / fringing / szum / pikselizacja, falowanie obrazu, podwójny obraz), pętla bicia serca, shake Fear
  powyżej progu.

## Faza 3: czy gracz coś widzi

- ❌ `UWatchableComponent`: stany Niewidoczny / Kątem oka / Patrzy + czas patrzenia.
  `WasRecentlyRendered()` jako filtr wstępny (zwraca też true dla zasłoniętych), kąt od środka ekranu
  (dot product), 2–3 trace do punktów bounds. Jeden subsystem sprawdza wszystkie komponenty na timerze ~10 Hz.
  Zdarzenia `OnSeen` / `OnLookedAt(Duration)` / `OnStoppedSeeing`.

## Faza 4: zawartość świata

- ❌ Konkretne podklasy `AInteractiveObject`: drzwi (zamykanie od środka), włączniki światła, okna,
  skrzynka z bezpiecznikami (zanik prądu). `BP_Door` istnieje jako pierwszy prototyp w Blueprincie.
- ❌ Notatki / dokumenty (rozszerzenie `AItemInspectable` o stronę tekstu).
- ❌ Upuszczanie przedmiotów.

## Faza 5: chowanie się

- ❌ Kucanie.
- ❌ `AHidingSpot` (szafa, łóżko): przejście kamery, ograniczony obrót, wyglądanie przez szparę.
- ❌ Stan „ukryty” na pawnie + delegat + wskaźnik na HUD.
- ❌ Hałas (`MakeNoise` / `UPawnNoiseEmitterComponent`) przy sprincie, upuszczeniu, trzaśnięciu drzwiami.
- ❌ Zasada: bezpieczny w kryjówce, chyba że wróg widział wejście. Najpierw wersja binarna, światło/cień później.

## Faza 6: AI

Do wykorzystania z szablonu Shooter: `UAIPerceptionComponent`, StateTree, zadanie Sense Enemies, warunek
Has Line of Sight.

- ❌ `AHorrorAIController` + StateTree: patrol → sprawdzanie hałasu → pościg → przeszukiwanie (w tym kryjówek)
  → rezygnacja → złapanie gracza.
- ❌ Gracz w kryjówce znika dla percepcji (`UAIPerceptionStimuliSourceComponent`).
- ❌ NavMesh + interfejs otwierania drzwi przez AI.
- ❌ Postacie oskryptowane (niewrogie): idź do punktu, stój, patrz na gracza.

## Faza 7: domknięcie gry

- ✅ Zapis / wczytanie → SaveKit podpięty (faza 0). Checkpointów nie będzie: autosave fabularny =
  zaznaczone `bAutoSave` na kroku questa (graf questa → szczegóły kroku). ❌ Do zrobienia: menu zapisu / wczytania.
- 🔌 Dialogi z wyborami (rozmowy, telefon) → DialogueSystem.
- ❌ Monolog / napisy w trakcie gry, bez zatrzymywania sterowania (widget dialogu przejmuje input —
  do sprawdzenia, czy wystarczy `bManageInputMode = false` i osobny widget).
- ❌ Śmierć / game over i restart od checkpointu.
- ❌ Menu główne, pauza, ustawienia (czułość, FOV, napisy), lista slotów zapisu.

## Kolejność

| # | Co | Zależy od | Rozmiar |
|---|---|---|---|
| 0 | Podpięcie Quest / Dialogue / Save | — | S–M |
| 1 | Trigger zdarzeń, blokada sterowania, fade | 0 | S |
| 2 | Camera shake, wymuszone spojrzenie, jumpscare | — | S |
| 3 | Wykrywanie wzroku gracza | — | S–M |
| 4 | Drzwi, światła, notatki | interakcja | M |
| 5 | Kucanie, kryjówki, hałas | interakcja | M |
| 6 | AI stalker | 4, 5, śmierć | L |
| 7 | Śmierć, checkpointy, menu, monolog | 0 | M |

Przy wdrażaniu każdego punktu: sygnatury API sprawdzać w źródłach UE 5.8 (zasada z CLAUDE.md).
