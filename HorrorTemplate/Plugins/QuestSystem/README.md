# Quest System (plugin UE 5.8)

Data-driven quest system oparty na Gameplay Tagach, z **edytorem grafu** (bloczki jak w dialogach).
Quest to graf kroków (steps). Każdy krok ma cele (objectives) i wyjścia: **Success** oraz dowolną liczbę
**gałęzi** (np. *Fail*), które mogą prowadzić do dowolnego kroku — także wstecz. Gra tylko **raportuje
zdarzenia**, a backend sam decyduje, co się postępuje i dokąd quest przechodzi.

Plugin ma dwa moduły:
- `QuestSystem` (Runtime) — dane, manager, replikacja, save, debug.
- `QuestSystemEditor` (Editor) — edytor grafu questa, tworzenie assetu, kompilacja grafu do danych.

## Instalacja

1. Rozpakuj do `HorrorTemplate/Plugins/QuestSystem/` (folder z `QuestSystem.uplugin`).
2. Wygeneruj pliki projektu i zbuduj `HorrorTemplateEditor` (komendy w CLAUDE.md).
3. Plugin projektu włącza się sam; jeśli nie — Edit > Plugins > Quest System.
4. Jeśli używasz go z C++ gry, dodaj `"QuestSystem"` do `PublicDependencyModuleNames` w `HorrorTemplate.Build.cs`.

## Konfiguracja (raz na projekt)

1. **Tagi** — konwencja (dowolna, ale spójna):
   - `Quest.<Łańcuch>.<Nazwa>` — id questów (np. `Quest.Main.Needle`)
   - `Step.*` — id kroków, opcjonalne (np. `Step.Needle.FindNeedle`)
   - `Objective.*` — id celów (np. `Objective.Needle.PickUpBox`)
   - `Event.*` — zdarzenia z gry (np. `Event.Item.PickedUp`, `Event.Box.Destroyed`, `Event.Reach.Barn`)
   - `Fact.*` / `Progress.*` — przyznawane tagi stanu świata
2. **Database**: Content Browser > Miscellaneous > Data Asset > `QuestDatabase`, potem
   Project Settings > Game > Quest System > Quest Database.
3. **Manager**: dodaj `QuestManagerComponent` do jednego aktora i ustaw `Manager Location` w Project Settings:
   - `PlayerController` — najprościej w tym projekcie: `BP_MainHorrorPlayerController` (tam już żyje inventory).
   - `GameState` — wspólny dziennik (single player / co-op ze wspólnym postępem).
   - `PlayerState` — osobny dziennik na gracza w multiplayerze.

## Tworzenie questa w edytorze grafu

Content Browser > Add > **Gameplay > Quest**. Dwuklik otwiera edytor:
- lewa strona — graf (PPM na pustym polu: **Step**, **Quest Completed**, **Quest Failed**),
- prawa strona — Details zaznaczonego bloczka; gdy nic nie jest zaznaczone — ustawienia całego questa
  (`QuestTag`, tytuł, wymagania, nagrody),
- pasek nad grafem — wynik kompilacji (zielony OK / żółte ostrzeżenia / czerwone błędy).

Graf kompiluje się sam przy każdej zmianie i przy zapisie. Bloczki:

| Bloczek | Piny | Znaczenie |
|---|---|---|
| **Start** | `Start` → | jeden na quest, nie da się usunąć; podłącz do pierwszego kroku |
| **Step** | → `In`, `Success` →, + 1 pin na każdą gałąź | krok z celami |
| **Quest Completed** | → `In` | kończy quest sukcesem |
| **Quest Failed** | → `In` | kończy quest porażką |

Wyjście prowadzi do jednego bloczka (nowe połączenie zastępuje stare), wejście przyjmuje dowolnie wiele połączeń.

### Krok (Step)

- `Title`, `Description`, opcjonalny `StepTag`.
- `Objectives` — typ wybierasz z dropdowna:
  - **Single Event** — jedno zdarzenie zalicza cel.
  - **Counter** — N zdarzeń (każde dodaje `Amount`).
  - **Have Amount** — `Amount` to aktualny stan („miej 3 baterie”); raportuj nową wartość przy każdej zmianie.
  - **Has Granted Tags** — zaliczany przez przyznane tagi, nie zdarzenia.
  - **Custom (Blueprint Logic)** — logika w Blueprincie.
- Cel nasłuchuje `EventTag`, a gdy ten jest pusty — swojego `ObjectiveTag`. `RequiredContextTags` — event musi nieść
  te tagi w kontekście.
- `CompletionMode` (wszystkie / dowolny), `bSequentialObjectives` (po kolei).
- `Branches` — dodatkowe wyjścia. Każda gałąź ma `Label` (napis na pinie), `Condition` (dowolny typ celu, np.
  Single Event `Event.Box.Destroyed`), `TagsToGrant` / `TagsToRemove`. Po dodaniu gałęzi na bloczku pojawia się pin.
- Tagi: `TagsToGrantOnEnter`, `TagsToRemoveOnEnter`, `TagsToGrantOnSuccess`, `TagsToRemoveOnSuccess`,
  `SkipIfHasAnyTags` (krok pomijany przez Success, np. flaga trybu `Mode.Demo`).
- `bAutoSave` — po ukończeniu kroku (Success albo dowolna gałąź; nie przy pominięciu) manager wysyła
  `OnSaveRequested(QuestTag, StepTag)`. Plugin sam nic nie zapisuje — podepnij to zdarzenie pod system zapisu gry.

Kolejność sprawdzania w kroku: **najpierw gałęzie, potem cele** — jeśli jedno zdarzenie postępuje cel i spełnia
warunek gałęzi, wygrywa gałąź.

## Przykład: igła dla dziadka

```
[Start] → Podnieś skrzynkę ─Success→ Idź do stodoły ─Success→ Znajdź igłę ─Success→ Idź do dziadka ─Success→ [Quest Completed]
               ▲                          │ Skrzynka zniszczona      │ Skrzynka zniszczona
               └──────────────────────────┴──────────────────────────┘
```

1. **Podnieś skrzynkę** — cel Single Event `Objective.Needle.PickUpBox` (EventTag `Event.Item.PickedUp`,
   RequiredContextTags `Item.Box`); `TagsToGrantOnSuccess = Progress.HasBox`.
2. **Idź do stodoły** — cel Single Event `Event.Reach.Barn` (postaw `QuestTriggerVolume` z tym tagiem);
   gałąź *Skrzynka zniszczona*: Condition Single Event `Event.Box.Destroyed`, `TagsToRemove = Progress.HasBox`,
   pin podłączony do **Podnieś skrzynkę**.
3. **Znajdź igłę** — cel Single Event `Event.Item.PickedUp` + kontekst `Item.Needle`; ta sama gałąź co wyżej.
4. **Idź do dziadka** — cel Single Event `Event.Talk.Grandpa`.

W kodzie skrzynki przy zniszczeniu: `ReportQuestEvent(Event.Box.Destroyed)`. Spawner skrzynki może słuchać
`OnQuestStepChanged` (albo mieć `QuestMarkerComponent` z `ObjectiveTags = Objective.Needle.PickUpBox`) i postawić
nową, gdy quest wróci do pierwszego kroku. Powrót resetuje cele kroku do zera.

Gałąź **niepodłączona** nie zmienia kroku — tylko przyznaje/zabiera swoje tagi i odpala `OnQuestBranchTaken`
(przydatne np. do podpowiedzi „Uważaj na skrzynkę!” bez cofania questa).

## Raportowanie zdarzeń

Blueprint: node **Report Quest Event** (Event Tag, Context Tags, Amount, Instigator).

C++:

```cpp
#include "QuestFunctionLibrary.h"

// najprościej
UQuestFunctionLibrary::ReportEvent(this, FQuestEvent(TAG_Event_Box_Destroyed));

// z kontekstem / ilością / graczem (w multiplayerze Instigator wybiera dziennik gracza)
FQuestEvent Event(TAG_Event_Item_PickedUp, 1, FGameplayTagContainer(TAG_Item_Needle));
Event.Instigator = PlayerPawn;
UQuestFunctionLibrary::ReportEvent(this, Event);
```

Zdarzenie, którego żaden aktywny krok nie słucha, jest ignorowane — można raportować wszystko bez sprawdzania,
czy quest trwa. Zmiany stanu działają tylko na serwerze (w single playerze zawsze).

## UI

- `OnQuestDataChanged` (jedno wywołanie po każdej operacji) + `GetQuestViews(Active)` / `GetQuestView(Tag)`.
  `FQuestView` ma tytuł questa, tytuł/opis bieżącego kroku i cele z `x / N`.
- Szczegółowe delegaty: `OnQuestStarted`, `OnQuestStepChanged(Quest, StepTag)`,
  `OnQuestBranchTaken(Quest, StepTag, BranchLabel)`, `OnObjectiveProgress`, `OnObjectiveCompleted`,
  `OnQuestCompleted`, `OnQuestFailed`, `OnTrackedQuestChanged`, `OnTagGranted`…
- `GetObjectiveProgressText` zwraca „3 / 5”.

## Markery w świecie

`QuestMarkerComponent` na aktorze: `ObjectiveTags` (lub `StepTags`) + `Show Marker` / `Hide Marker` w Blueprincie.
Widoczny, gdy któryś z celów aktualnie przyjmuje zdarzenia. Bez ticka, działa na klientach.

## Zapis / odczyt

**USaveGame**: `UPROPERTY() FQuestSaveData Quests;` + `ExportSaveData()` / `ImportSaveData()`.

**System na FArchive** (jak `ISaveable` w ShipGraveyard3):

```cpp
void AMyGameState::OnActorSaved(FArchive& Ar)  { QuestManager->SerializeQuestState(Ar); }
void AMyGameState::OnActorLoaded(FArchive& Ar) { QuestManager->SerializeQuestState(Ar); }
```

Zapis trzyma **id kroku** (GUID bloczka), a cele/gałęzie dopasowuje po tagu/id — przestawianie i edycja grafu nie
psują starych zapisów. Jeśli zapisany krok został usunięty z grafu, quest startuje od nowa (z ostrzeżeniem w logu).
Jeśli save wczytuje się później niż tick po BeginPlay, wyłącz `bEvaluateOnBeginPlay`.

**Autosave fabularny**: zaznacz `bAutoSave` na kroku i obsłuż `OnSaveRequested` (serwer). Zdarzenie przychodzi raz na
operację, po wszystkich pozostałych delegatach, więc stan questów jest już końcowy. Bezpieczniej zapisać w następnej
klatce, żeby kod, który zgłosił zdarzenie (podniesienie przedmiotu, drzwi), zdążył skończyć swoją pracę.

## Własne typy celów

C++ — dowolny `USTRUCT` dziedziczący po `FQuestObjective` pojawi się w dropdownie celów i warunków gałęzi:

```cpp
USTRUCT(BlueprintType, meta = (DisplayName = "Survive Time"))
struct FQuestObjective_SurviveTime : public FQuestObjective
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Objective")
	int32 Seconds = 60;

	virtual int32 GetTargetCount() const override { return Seconds; }
	virtual bool HandleEvent(const FQuestEvent& Event, FQuestObjectiveState& State) const override
	{
		const FQuestObjectiveState Before = State;
		State.CurrentCount = FMath::Min(State.CurrentCount + Event.Amount, Seconds);
		State.bCompleted = State.CurrentCount >= Seconds;
		return State != Before;
	}
};
```

Blueprint — podklasa `QuestObjectiveLogic` + cel typu `Custom`. Logika działa na CDO: **nie trzymaj w niej stanu**
i **nie zmieniaj z niej questów** (tylko odczyt) — postęp idzie przez `State`.

## API managera (najważniejsze)

| Funkcja | Opis |
|---|---|
| `StartQuest` / `StartQuestByTag` | start (z wymaganiami lub bez) |
| `ReportEvent` / `ReportEventStruct` | zdarzenie z gry |
| `CompleteObjective` | wymuś zaliczenie celu |
| `CompleteCurrentStep` | wyjdź z kroku przez Success (przycisk „pomiń”, cheaty) |
| `SetQuestStep` / `SetQuestStepByIndex` | skok do kroku (po `StepTag` / indeksie) |
| `CompleteQuest` / `FailQuest` / `AbandonQuest` / `ResetQuest` | koniec / reset |
| `GrantTag(s)` / `RemoveTag(s)` / `HasGrantedTag` | tagi stanu świata |
| `IsQuestAtStep`, `GetCurrentStepTag`, `GetActiveObjectiveTags`, `GetActiveStepTags` | zapytania |

## Komendy konsoli (poza Shipping)

```
Quest.Start <QuestTag>                      start z pominięciem wymagań
Quest.Event <EventTag> [Amount] [ContextTag...]
Quest.CompleteStep <QuestTag>
Quest.SetStep <QuestTag> <StepTag | Index>
Quest.Complete / Quest.Fail / Quest.Reset <QuestTag>
Quest.GrantTag / Quest.RemoveTag <Tag>
Quest.Dump                                  cały stan do logu (LogQuestSystem)
```

Szczegółowe logi: Project Settings > Game > Quest System > Verbose Logging.

## Zasady działania warte zapamiętania

- Tagi stanu (`GrantedTags`, wymagania, skip, fail) porównywane są **dokładnie**; event tagi — **hierarchicznie**.
- Krok bez celów i bez gałęzi przechodzi od razu przez Success. Krok bez celów, ale z gałęziami, czeka na gałąź.
- Niepodłączony **Success** kończy quest sukcesem (edytor ostrzega).
- Zapętlenie bez czekania na gracza (np. dwa puste kroki wskazujące na siebie) jest wykrywane: po 256 przejściach
  w jednej operacji quest kończy się porażką z błędem w logu.
- Gałąź z warunkiem **Has Granted Tags** sprawdza tagi przy wejściu do kroku — jeśli wracasz do kroku, a fakt
  nadal jest przyznany, gałąź odpali od razu. Zabierz ten tag w `TagsToRemove` gałęzi.
- `bAutoStart` startuje quest tylko raz (gdy nigdy nie był rozpoczęty). Failed/Abandoned można startować ponownie
  ręcznie; Completed — tylko z `bRepeatable`.
- `SetQuestStep` nie zabiera już przyznanych tagów.
- Klient dostaje `OnQuestStepChanged`, ale nie `OnQuestBranchTaken` (to zdarzenie jest tylko na serwerze).
- Edytor: działa Delete i Select All; **kopiuj/wklej bloczków nie jest jeszcze obsługiwane**.

## Struktura

```
Source/QuestSystem/            (Runtime)
  Public/  QuestSystemTypes.h      enumy, FQuestEvent, FQuestTransition, widoki UI, struktury save
           QuestObjectives.h       typy celów + UQuestObjectiveLogic
           QuestDefinition.h       FQuestStep, FQuestBranch, UQuestDefinition (skompilowany graf)
           QuestDatabase.h         UQuestDatabase
           QuestSettings.h         Project Settings
           QuestManagerComponent.h manager (stan, przejścia, replikacja, delegaty, save)
           QuestFunctionLibrary.h  GetQuestManager, ReportQuestEvent
           QuestMarkerComponent.h  marker w świecie
           QuestTriggerVolume.h    trigger „dojdź do miejsca”
Source/QuestSystemEditor/      (Editor)
  Private/ QuestGraphNodes.*       bloczki Start / Step / End
           QuestGraphSchema.*      zasady łączenia, menu PPM
           QuestGraphCompiler.*    graf -> UQuestDefinition::Steps
           QuestDefinitionEditor.* okno edytora (graf + Details)
           AssetDefinition_QuestDefinition.*, QuestDefinitionFactory.*  integracja z Content Browserem
```
