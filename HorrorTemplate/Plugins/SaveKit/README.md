# SaveKit

System zapisu gry dla Unreal Engine 5 (plugin C++, moduł Runtime `SaveKit`).

## Instalacja w nowym projekcie

1. Skopiuj folder `SaveKit` do `<Projekt>/Plugins/SaveKit`.
2. W `<Projekt>.Build.cs` dodaj `"SaveKit"` do `PublicDependencyModuleNames`
   (albo `Private...`, jeśli nagłówki SaveKit includujesz tylko w plikach .cpp).
3. Prawy klik na `.uproject` → *Generate Visual Studio project files*, potem build.
4. Ustawienia: *Project Settings → Plugins → Save Kit* (zapisywane w `DefaultGame.ini`,
   sekcja `[/Script/SaveKit.SaveKitSettings]`).

## Includy

```cpp
#include "SaveKitSubsystem.h"    // USaveKitSubsystem - zapis / wczytanie / sloty
#include "SaveKitSaveable.h"     // ISaveKitSaveable - interfejs zapisywanego obiektu
#include "SaveKitIdComponent.h"  // USaveKitIdComponent - stałe ID aktora
#include "SaveKitIdSubsystem.h"  // FSaveKitActorRef - zapisywalna referencja do aktora
#include "SaveKitSettings.h"     // USaveKitSettings
#include "SaveKitTypes.h"        // enumy, FSaveKitPolicy, FSaveKitSlotInfo, LogSaveKit
```

## Zależności

Tylko moduły silnika: Core, CoreUObject, Engine, DeveloperSettings, ImageWrapper, ApplicationCore.
Plugin nie zależy od żadnego kodu gry.

## Migracja z modułu gry (np. AirportSim2)

Jeśli klasy SaveKit żyły wcześniej w module gry, Blueprinty, ustawienia i istniejące zapisy
odwołują się do `/Script/<ModułGry>.SaveKit...`. Dodaj do `Config/DefaultEngine.ini`
(zamień `AirportSim2` na nazwę starego modułu):

```ini
[CoreRedirects]
+ClassRedirects=(OldName="/Script/AirportSim2.SaveKitSubsystem",NewName="/Script/SaveKit.SaveKitSubsystem")
+ClassRedirects=(OldName="/Script/AirportSim2.SaveKitIdSubsystem",NewName="/Script/SaveKit.SaveKitIdSubsystem")
+ClassRedirects=(OldName="/Script/AirportSim2.SaveKitRefLibrary",NewName="/Script/SaveKit.SaveKitRefLibrary")
+ClassRedirects=(OldName="/Script/AirportSim2.SaveKitIdComponent",NewName="/Script/SaveKit.SaveKitIdComponent")
+ClassRedirects=(OldName="/Script/AirportSim2.SaveKitSettings",NewName="/Script/SaveKit.SaveKitSettings")
+ClassRedirects=(OldName="/Script/AirportSim2.SaveKitSaveable",NewName="/Script/SaveKit.SaveKitSaveable")
+StructRedirects=(OldName="/Script/AirportSim2.SaveKitPolicy",NewName="/Script/SaveKit.SaveKitPolicy")
+StructRedirects=(OldName="/Script/AirportSim2.SaveKitSlotInfo",NewName="/Script/SaveKit.SaveKitSlotInfo")
+StructRedirects=(OldName="/Script/AirportSim2.SaveKitActorRef",NewName="/Script/SaveKit.SaveKitActorRef")
+EnumRedirects=(OldName="/Script/AirportSim2.ESaveKitScope",NewName="/Script/SaveKit.ESaveKitScope")
+EnumRedirects=(OldName="/Script/AirportSim2.ESaveKitSlotStatus",NewName="/Script/SaveKit.ESaveKitSlotStatus")
+EnumRedirects=(OldName="/Script/AirportSim2.ESaveKitLoadMode",NewName="/Script/SaveKit.ESaveKitLoadMode")
+EnumRedirects=(OldName="/Script/AirportSim2.ESaveKitStorage",NewName="/Script/SaveKit.ESaveKitStorage")
+EnumRedirects=(OldName="/Script/AirportSim2.ESaveKitCompression",NewName="/Script/SaveKit.ESaveKitCompression")
+EnumRedirects=(OldName="/Script/AirportSim2.ESaveKitClientSavePolicy",NewName="/Script/SaveKit.ESaveKitClientSavePolicy")
+FunctionRedirects=(OldName="/Script/AirportSim2.SaveKitSlotEvent__DelegateSignature",NewName="/Script/SaveKit.SaveKitSlotEvent__DelegateSignature")
+FunctionRedirects=(OldName="/Script/AirportSim2.SaveKitSlotResultEvent__DelegateSignature",NewName="/Script/SaveKit.SaveKitSlotResultEvent__DelegateSignature")
+FunctionRedirects=(OldName="/Script/AirportSim2.SaveKitProgressEvent__DelegateSignature",NewName="/Script/SaveKit.SaveKitProgressEvent__DelegateSignature")
+FunctionRedirects=(OldName="/Script/AirportSim2.SaveKitRestoreFinishedEvent__DelegateSignature",NewName="/Script/SaveKit.SaveKitRestoreFinishedEvent__DelegateSignature")
+FunctionRedirects=(OldName="/Script/AirportSim2.SaveKitSimpleEvent__DelegateSignature",NewName="/Script/SaveKit.SaveKitSimpleEvent__DelegateSignature")
```

W `Config/DefaultGame.ini` zmień nagłówek sekcji ustawień:
`[/Script/AirportSim2.SaveKitSettings]` → `[/Script/SaveKit.SaveKitSettings]`.

W nowych projektach (bez starego modułu) redirectów nie potrzebujesz.
