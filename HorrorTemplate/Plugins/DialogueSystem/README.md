# Dialogue System – plugin UE 5.8

System dialogów wydzielony z projektu **Lombard**. Zawiera:

| Moduł | Zawartość |
|---|---|
| `DialogueSystem` (Runtime) | `UDialogueAsset`, `UDialogueComponent`, warunki (`FDialogueRequirement_*`, `UDialogueCondition`), akcje (`UDialogueAction`), `UDialogueMainWidget`, `UTypewriterSubsystem`, `IDialogueStateProvider`, `UDialogueFunctionLibrary` |
| `DialogueSystemEditor` (Editor) | edytor grafu dialogu (węzły Start / Line / Option / Branch, kompilator grafu, własny wygląd węzłów, fabryka assetu) |
| `Content/UI` | `WBP_DialogueMainWidget`, `WBP_DialogueOptionWidget` |
| `Content/Examples` | `DT_Dialogue_Test` |

Wymaga pluginu **CommonUI** (włącza się automatycznie jako zależność).

## Instalacja

1. Rozpakuj zip do `<TwójProjekt>/Plugins/` → `<TwójProjekt>/Plugins/DialogueSystem/DialogueSystem.uplugin`.
2. Projekt musi być C++ (jeśli jest tylko BP: *Tools → New C++ Class* dowolnej klasy, żeby powstał folder `Source`).
3. PPM na `.uproject` → *Generate Visual Studio project files*, zbuduj w IDE i odpal edytor.
4. W Content Browserze włącz *Settings → Show Plugin Content* – widoki są w `DialogueSystem Content/UI`.
5. Po pierwszym otwarciu `WBP_DialogueMainWidget`, `WBP_DialogueOptionWidget` i `DT_Dialogue_Test`: **Compile** i **Save** (zapisuje je już z nowymi ścieżkami klas).

> **Nie dodawaj tego pluginu do projektu Lombard**, dopóki Lombard ma własne klasy `UDialogueAsset`, `UDialogueComponent` itd. Takie same nazwy klas w dwóch modułach = błąd UHT.

## Co się zmieniło względem Lombarda

| Lombard | Plugin |
|---|---|
| `ALombardPlayerController*` w `StartDialogue`, `UDialogueAction::Execute`, kontekście | `APlayerController*` (rzutuj na swoją klasę) |
| `FDialogueLombardContext` | `FDialogueSystemContext` |
| Tagi z `UProgressManagerComponent` na PlayerState | interfejs `IDialogueStateProvider` (szukany na PlayerState → Controller → Pawn i ich komponentach) |
| `ALombardPlayerController::BeginDialogue` (stack FrontendUIFramework) | `UDialogueFunctionLibrary::BeginDialogue` (dowolny stack CommonUI albo viewport) |
| Input mode ustawiał kontroler | `UDialogueMainWidget::bManageInputMode` (domyślnie `true`) |
| `TagWithValue.Tag` ograniczony do `Progress.*` | dowolny tag |

`Config/DefaultDialogueSystem.ini` zawiera CoreRedirects `/Script/Lombard.*` → `/Script/DialogueSystem.*` (oraz `LombardEditor` → `DialogueSystemEditor`), więc assety skopiowane / zmigrowane z Lombarda (dialogi, własne BP warunki i akcje) ładują się bez naprawiania. Jeśli w Twojej wersji silnika redirecty z pluginu nie zadziałają, skopiuj sekcję `[CoreRedirects]` do `Config/DefaultEngine.ini` projektu.

## Użycie

### 1. NPC
Dodaj `DialogueComponent` do aktora NPC i ustaw `Dialogue` (asset typu *Dialogue*: PPM w Content Browserze → *Miscellaneous → Dialogue*). Dwuklik na asset otwiera edytor grafu.

### 2. Rozpoczęcie rozmowy
Blueprint (np. w PlayerController przy interakcji):

```
Begin Dialogue (Player Controller = self,
                Dialogue Component = <komponent NPC>,
                Widget Class = WBP_DialogueMainWidget,
                Widget Stack = <opcjonalnie stack Modal z CommonUI>)
```

C++:

```cpp
#include "Dialogue/DialogueFunctionLibrary.h"

bool bStarted = false;
UDialogueFunctionLibrary::BeginDialogue(this, NpcDialogueComponent, DialogueWidgetClass, ModalStack, bStarted);
```

Bez stacka widget idzie prosto do viewportu i sam się usuwa po zakończeniu rozmowy.

### 3. Tagi dla warunków (`IDialogueStateProvider`)
Warunki *Tag*, *Tag Query* i *Tag With Value* pytają obiekt implementujący `IDialogueStateProvider`. Przykład komponentu na PlayerState (odpowiednik `UProgressManagerComponent`):

```cpp
// MyProgressComponent.h
#include "Dialogue/DialogueStateProvider.h"

UCLASS(meta = (BlueprintSpawnableComponent))
class UMyProgressComponent : public UActorComponent, public IDialogueStateProvider
{
	GENERATED_BODY()
public:
	virtual void GetDialogueTags_Implementation(FGameplayTagContainer& OutTags) const override
	{
		for (const TPair<FGameplayTag, float>& Pair : ProgressTagMap) { OutTags.AddTag(Pair.Key); }
	}

	virtual bool HasDialogueTagValue_Implementation(FGameplayTag Tag, float Value, bool bTotal) const override
	{
		const float* Current = ProgressTagMap.Find(Tag);
		return Current && (bTotal || *Current >= Value);
	}

	UPROPERTY(EditAnywhere, SaveGame)
	TMap<FGameplayTag, float> ProgressTagMap;
};
```

Interfejs można też zaimplementować w Blueprincie (*Class Settings → Implemented Interfaces → Dialogue State Provider*).

### 4. Własne warunki i akcje
- Warunek: Blueprint dziedziczący po `DialogueCondition` → nadpisz `IsMet` (i opcjonalnie `GetDescription`). W węźle wybierz *Custom (Blueprint) Requirement*. Tagi gracza: `Get Dialogue Tags (Context)`.
- Akcja: Blueprint dziedziczący po `DialogueAction` → nadpisz `Execute`. Dodaj ją w węźle *Option → Actions*.

### 5. Własny widok
Zrób Widget Blueprint z rodzicem `DialogueMainWidget`, zaimplementuj `BP_ShowNode` i wołaj `RequestContinue` / `RequestSelectOption` z przycisków (wzór: `WBP_DialogueMainWidget`). Efekt pisania: `Typewriter Subsystem → Start Typewriter`.
