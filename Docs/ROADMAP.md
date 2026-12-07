# Roadmapa mechanik — HorrorTemplate (styl Fears to Fathom)

Stan na 2026-12-07. Legenda: ✅ gotowe · 🔌 jest w pluginie, brakuje podpięcia do gry · ❌ do zrobienia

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

- ❌ Dodać `QuestSystem`, `DialogueSystem`, `SaveKit` do `PublicDependencyModuleNames` w `HorrorTemplate.Build.cs`
  (bez tego C++ gry nie widzi pluginów; z Blueprintów działają).
- ❌ Zbudować QuestSystem — w folderze pluginu nie ma jeszcze `Binaries/`, więc wersja 1.1 nie była budowana.
- ❌ `QuestManagerComponent` na `BP_MainHorrorPlayerController` + `QuestDatabase` w Project Settings.
- ❌ Raportowanie zdarzeń z gry: podniesienie przedmiotu (`Event.Item.PickedUp` + `ItemTag` w kontekście),
  użycie `AInteractiveObject` (np. `Event.Interact.*` z tagiem obiektu), odblokowanie zamka.
- ❌ `IDialogueStateProvider` czytający tagi z QuestManagera — jedno źródło prawdy dla flag fabuły.
- ❌ Akcja dialogu `GrantTag` / `ReportQuestEvent` (np. rozmowa zalicza cel questa).
- ❌ SaveKit: `ISaveKitSaveable` na ekwipunku (referencje do przedmiotów przez `FSaveKitActorRef` albo klasa + stan),
  przedmiotach (bateria), `AInteractiveObject` (`bUnlocked`, otwarte/zamknięte) i QuestManagerze.
- ❌ Lista celów na HUD (`OnQuestDataChanged` + `GetQuestViews`).

## Faza 1: skryptowanie zdarzeń

- 🔌 Flagi fabuły → tagi przyznawane przez QuestSystem.
- 🔌 Cele / zadania („Wynieś śmieci”, „Zamknij drzwi”) → QuestSystem.
- 🔌 Trigger „dojdź do miejsca” → `QuestTriggerVolume`.
- ❌ Ogólny trigger zdarzeń niezależny od questów (odpala jumpscare, dźwięk, sekwencję; warunek na tag).
  `QuestTriggerVolume` tylko raportuje zdarzenie do questów.
- ❌ Blokada sterowania na czas scenek, fade in/out, przeskok czasu („idziesz spać”).

## Faza 2: kamera i odczucia

- ❌ Camera shake na życzenie: presety `UCameraShakeBase` + jedna funkcja `PlayCameraShake(Preset, Scale)`.
- ❌ Wymuszone spojrzenie na punkt (z blokadą sterowania).
- ❌ Head bob, kroki zależne od powierzchni (Physical Material).
- ❌ Aktor jumpscare: dźwięk + mesh + shake + wymuszone spojrzenie.
- ✅ Filtr VHS (`M_PP_VHS`).
- ❌ Post-process strachu sterowany z gry (narastająca winieta, rozmycie, mocniejsze zakłócenia VHS).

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

- 🔌 Zapis / wczytanie / autosave → SaveKit. ❌ Do zrobienia: aktor checkpointu wołający autosave.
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
