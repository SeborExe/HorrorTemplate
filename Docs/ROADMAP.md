# Roadmapa mechanik — HorrorTemplate (styl Fears to Fathom)

Silnik: **UE 5.9** (projekt przeniesiony z 5.8 dnia 2026-12-13). Stan na 2026-12-19. Legenda: ✅ gotowe · 🔨 kod napisany, czeka na build/test · 🔌 jest w pluginie, brakuje podpięcia do gry · ❌ do zrobienia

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
- ✅ Ogólny trigger zdarzeń (test 2026-12-07): `AHorrorEventTrigger` w `Events/` — box lub wywołanie
  z BP, flagi fabuły, Watch Rule, opóźnienie, raz (zapis) lub powtarzalny z cooldownem; reakcje: flagi fabuły,
  dźwięk (Focus Point / 2D), shake, strach, wymuszone spojrzenie, lista jumpscare'ów, event Event Triggered,
  dispatcher On Triggered, `Event.Trigger.Fired` do questów.
- ✅ Sterowanie scenkami (test 2026-12-07): `USceneControlComponent` na kontrolerze — Lock / Unlock
  Controls (ruch, rozglądanie, interakcja), Fade Out / In, Show / Hide Scene Text (eventy w HUD); węzły
  asynchroniczne Fade Screen i Time Skip (Blackout / Finished).

## Faza 2: kamera i odczucia

- ✅ Camera shake na życzenie: presety Impact / Rumble / Fear (pętla), `UHorrorCameraLibrary` Play /
  Play At Location / Stop + globalna intensywność (pod ustawienia), akcja dialogu Play Camera Shake.
- ✅ Wymuszone spojrzenie: `UForcedLookComponent` na kontrolerze, węzły Force Look At Location / Component,
  Stop Forced Look; płynny obrót, przytrzymanie, blokada rozglądania i ruchu.
- ✅ Head bob + kroki (test 2026-12-07): `UHeadBobComponent` na pawnie — kołysanie zależne od
  prędkości (chód / sprint), ugięcie przy lądowaniu, kroki w rytm kołysania z dźwiękiem wg Physical Material,
  event On Footstep (pod hałas dla AI).
- ✅ Aktor jumpscare: `AJumpscareActor` w `Events/` — trigger box lub wywołanie
  z BP, warunki na flagach fabuły, opóźnienie, pokazanie meshy, dźwięk, shake, wymuszone spojrzenie,
  eventy Jumpscare Started / Ended, zdarzenie `Event.Scare.Triggered` do questów, zapis „już był”.
- ✅ Filtr VHS (`M_PP_VHS`).
- ✅ Strach (test 2026-12-07): `UFearComponent` na pawnie — poziom bazowy (fabuła,
  zapisywany) + skoki (jumpscare: Fear Amount) opadające z czasem; post-process (winieta, aberracja, ziarno,
  desaturacja), parametr `Fear` w `MPC_Horror` czytany przez `M_PP_VHS` (podpięte wg `Docs/VHS_Fear.md`: mocniejszy
  jitter / tearing / fringing / szum / pikselizacja, falowanie obrazu, podwójny obraz, winieta „tunel”), pętla bicia serca, shake Fear
  powyżej progu.

## Faza 3: czy gracz coś widzi

- ✅ Wykrywanie wzroku (test 2026-12-07) w `Events/`:
  - `UHorrorVisionLibrary`: stan Niewidoczny / Kątem oka (na ekranie) / Patrzy — punkt w viewporcie + trace
    Visibility z kamery (ignoruje gracza i trzymane przedmioty), 3 punkty z bounds meshy; węzły Get Actor /
    Location Watch State;
  - `UWatchSubsystem`: jeden timer 10 Hz dla wszystkich obserwowanych obiektów;
  - `UWatchableComponent`: stan, czas patrzenia, eventy On Seen / On Stopped Seeing / On Look Started /
    On Look Ended / On Look Time Reached, zdarzenia do questów `Event.Watch.Seen` / `.LookedAt` (kontekst
    `WatchTag`), wszystkie eventy z referencją do gracza (Player), strach przy zauważeniu / spojrzeniu /
    po czasie patrzenia i narastający podczas patrzenia;
  - jumpscare: Watch Rule — Always / Only When Not Seen / Only When Looked At (czeka, aż warunek się spełni).

## Faza 4: zawartość świata

- ✅ Drzwi (test 2026-12-07): `ADoorActor` — E otwiera / zamyka płynnie (od gracza), Open To
  (uchylanie), Slam (trzaśnięcie + shake z odległością), Set Bolted, szarpnięcie i dźwięk przy zamkniętych,
  dźwięki, eventy BP, `Event.Door.Opened` / `.Closed`, zapis stanu; `ADoorBolt` — zasuwa od środka;
  testowe meshe `SourceArt/Doors/`.
- ✅ Uchylanie drzwi (test 2026-12-08): klik E = pełne otwarcie / zamknięcie, trzymanie E = powolne
  uchylanie (puszczasz — zostają uchylone, trzymasz dalej — otwierają się do końca; na otwartych — powolne
  przymykanie); ogólna obsługa trzymania klawisza interakcji w `AInteractiveObject` (pod szuflady, szafki).
- ✅ Szarpanie zamkniętych drzwi (test 2026-12-08): kilka szarpnięć skrzydła w stronę otwierania dla
  gracza, odbicie od zamka, dźwięk Locked Sound, lekki shake.
- ✅ Światła i prąd (test 2026-12-08): `ULampComponent` (lampa: światło + świecący materiał `M_Bulb`,
  migotanie, przepalenie, obwód), `ALightSwitch` (włącznik, zapis), `AFuseBox` (Trip Power = zanik prądu
  z migotaniem, dźwiękiem i strachem; E przywraca, opcjonalnie wymaga bezpiecznika; otwierana klapa z zapisem;
  hak pod minigierkę: `Fuse Box Used` + `Restore Power`), `UPowerSubsystem` (obwody jako tagi),
  `Event.Power.Lost` / `.Restored`; obiekty bez akcji nie łapią focusu (`Is Interaction Available`);
  testowe meshe `SourceArt/Power/`.
- ✅ Minigierka przy skrzynce z bezpiecznikami (test 2026-12-17, instrukcja `Docs/FuseBox_Minigame_Setup.md`):
  przełączniki w BP (`Switch1`..`SwitchN`) trzeba podnieść we właściwej kolejności (`Solution Order`, wskazówka na
  notatce `DA_Note_FuseBox`); kamera przy skrzynce z lekkim rozglądaniem i lampką, ruch zablokowany, przełącznik na
  środku ekranu podświetlony, LPM / E przełącza, Esc wychodzi bez kary (bezpiecznik zostaje w środku); pomyłka =
  iskra, hałas słyszalny dla stalkera, trochę strachu, wszystkie przełączniki w dół; dobra kolejność = prąd wraca,
  kamera wraca sama. Rozwiązanie zapisywane; kolejny zanik prądu zbija przełączniki.
- ❌ Okna (odłożone, brak konkretnej mechaniki).
- ✅ Notatki i dziennik (test 2026-12-08): `ANoteItem` — E ogląda, E czyta (tekst na ekranie, strony LPM / PPM,
  E / Esc wraca), opcja od razu czytania; treść w Data Assecie `UNoteData` (`DA_Note_*`,
  dziennik trzyma referencję do assetu); pierwsze przeczytanie: flagi fabuły, `Event.Note.Read`, event Note Read;
  `UJournalComponent` na kontrolerze — dziennik pod J (kursor, blokada ruchu), zapis; HUD: Note Reading Changed,
  Journal Toggled, Journal Entry Added („Journal updated”); testowy mesh kartki `SourceArt/Notes/`.
- ✅ Telefon, etap 1 (test 2026-12-13; `Docs/Phone_Setup.md` + `Phone_Fix_1`..`5`): własny model bez logo
  (`SourceArt/Phone/`, skrypt), TAB wyciąga / chowa (animacja proceduralna + IK prawej ręki; telefon na sockecie
  `PhoneSocket` w dłoni, poza dopasowana do zasięgu ręki i zgięcia nadgarstka),
  ekran domowy z aplikacjami (strzałki / kółko, LPM / E, PPM / Esc), aplikacja Latarka; TAB przy włączonej latarce =
  trzymanie telefonu jak latarki (zwykłe sterowanie, PPM przełącza światło), przytrzymanie TAB chowa od razu i gasi;
  wspólna bateria, stalker widzi światło jak latarkę; przedmiot z prawej ręki chowany na czas telefonu; zapis
  baterii. `UHorrorPhoneComponent` na kontrolerze, `AHorrorPhone` (dziecko latarki), `UHorrorPhoneApp`,
  `UHorrorPhoneWidget`. Dalsze etapy: dziennik jako aplikacja, połączenia przez dialog.
- ✅ Telefon, etap 2: aplikacja Wiadomości (2026-12-13, `Docs/Messages_Setup.md`, sprawdzone w PIE): kontakty
  (`DA_Contact_*`), rozmowy SMS jako dialogi (`DLG_SMS_*`), odpowiedzi do wyboru, pisanie / wysyłanie, plakietki,
  baner w telefonie i w HUD, zapis rozmów; w Wiadomościach telefon podjeżdża bliżej oczu (Read Pose), czat
  przewija się strzałkami także przy odpowiedziach.
- ✅ Telefon, etap 3: Aparat i Galeria (2026-12-13, `Docs/Camera_Setup.md` + `Camera_Fix_1`, sprawdzone w PIE,
  poprawki potwierdzone 2026-12-14): widok aparatu (filtr, zoom 1-3x, tryby Photo / Flash / Night), zdjęcia z celami
  (`UHorrorPhotoTargetComponent`: zawsze / tylko przez aparat / tylko na zdjęciu), galeria z usuwaniem, zapis zdjęć
  (JPEG), limit 30. Zdjęcia mają Lumen jak wizjer (przechwytywanie sceny domyślnie go wyłącza), Night rozjaśnia
  wzmocnieniem koloru, ukryte cele nie świecą przez Lumen.
- ✅ Telefon, etap 4: Dziennik i połączenia (2026-12-14, `Docs/Phone_Calls_Setup.md` + `Phone_Calls_Fix_1`, przetestowane przez użytkownika 2026-12-14):
  aplikacja Dziennik (te same wpisy co J, plakietka nowych wpisów); połączenia przychodzące
  (`UHorrorPhoneCallComponent` „Calls”: dzwonienie, odbierz / odrzuć / nieodebrane, telefon przy uchu, rozmowa na
  grafie dialogu bez obracania kamery, rejestr połączeń w aplikacji Telefon, zapis rejestru).
  Poprawka `Phone_Calls_Fix_1` (2026-12-14): jedna kolejka powiadomień na HUD (SMS / dzwoni / nieodebrane nie
  nachodzą na siebie), ponowne wejście w trigger nie restartuje trwającej rozmowy SMS.
- ✅ Upuszczanie i rzucanie (test 2026-12-08): G klik = upuszczenie przedmiotu z prawej ręki (potem lewej)
  z fizyką, G trzymane = rzut (siła rośnie z czasem, pasek na HUD, cięższe przedmioty lecą wolniej — masa
  z fizyki mesha); przedmiot zachowuje stan (latarka świeci dalej), skalę i zapisuje się w levelu; dźwięk
  uderzenia zależny od siły + event Item Impact (pod hałas dla AI w fazie 5).

## Faza 5: chowanie się

- ✅ Kucanie (test 2026-12-08): Ctrl / C — trzymanie lub przełącznik (`bToggleCrouch`), kapsuła 96 → 55,
  prędkość 90, płynne opuszczenie widoku i rąk o 60 cm, mniejszy head bob i cichsze kroki; skok / sprint wstaje,
  pod niskim sufitem czeka, aż będzie miejsce.
- ✅ Przyglądanie się (test 2026-12-08): Q trzymane — lekkie przybliżenie (FOV × 0.85 ≈ 1,25×), ręce i trzymany
  przedmiot przybliżają się razem ze światem, płynne wejście / wyjście, wolniejsze rozglądanie; `UFocusZoomComponent`.
- ✅ Kryjówki (test 2026-12-09): `AHidingSpot` — E wchodzi (kamera leci łukiem przez punkt wejścia przed meblem,
  bez przenikania; drzwi szafy otwierają się i zamykają), w środku rozglądanie w granicach, LPM = wyglądanie
  (kamera trzyma dystans od drzwi, drzwi lekko się uchylają), spacja = wstrzymanie oddechu (6 s, potem głośne
  złapanie powietrza = hałas), Q = zoom, E wychodzi przed mebel (Esc od 2026-12-10 = pauza) (postać pojawia się dopiero po powrocie
  kamery); stan „ukryty” w `UHidingComponent` na pawnie (pod AI), HUD: podpowiedzi i pasek oddechu; `BP_Wardrobe`,
  `BP_Bed`, testowe meshe `SourceArt/Hiding/`.
- ✅ Hałas (test 2026-12-10, przez słuch stalkera): `UHorrorNoiseLibrary::ReportNoise` → słuch AI
  (`UAISense_Hearing`) + event On Noise; kroki (chód 0.3, sprint 1, kucanie × 0.35, lądowanie wg wysokości),
  uderzenia rzuconych / upuszczonych przedmiotów (odwrócenie uwagi), drzwi (otwarcie, zamknięcie, skrzypienie,
  szarpanie, zasuwa, trzaśnięcie); podgląd: konsola `Horror.Noise.Debug 1`.
- ✅ Zasada: bezpieczny w kryjówce, chyba że wróg widział wejście (test 2026-12-10): widział
  wejście albo usłyszał złapanie powietrza = wyciąga gracza; inaczej zagląda losowo i znajduje z szansą 0.7
  (0.2 przy wstrzymanym oddechu). Światło/cień później.

## Faza 6: AI

Decyzja (2026-12-09): stalker w skryptach (jak Fears to Fathom), logika jako maszyna stanów w C++ zamiast
StateTree / AI Perception; złapanie = jumpscare + wczytanie zapisu; na początek manekin UE5.

- ✅ Stalker (test 2026-12-10; instrukcja edytora `Docs/Stalker_Setup.md`, mapa testowa `Lvl_StalkerTest`):
  `AStalkerCharacter` + `AStalkerAIController` (`AI/`). Komendy dla skryptów: aktywuj / dezaktywuj / pojaw
  się, trasa (`AStalkerRoute`: punkty z postojem i rozglądaniem, pętla / tam i z powrotem / raz /
  losowo; losowość: zawracanie w połowie trasy, zmienne czasy postojów, niespodziewane przystanki), idź do,
  sprawdź miejsce, przeszukaj obszar, sprawdź kryjówkę, pościg, odejdź i zniknij. Sam z siebie: wzrok (stożek,
  zasięg, ściany, pasek podejrzliwości, kucanie pomaga), słuch (system hałasu, przez ściany słabiej) →
  sprawdzanie hałasu → pościg → przeszukiwanie (w tym kryjówek) → rezygnacja → powrót do trasy.
  Debug: `Horror.Stalker.Debug 1`.
- ✅ Gracz w kryjówce jest niewidoczny dla stalkera (sprawdza `UHidingComponent::IsHidden`).
- ✅ NavMesh + otwieranie drzwi przez AI (skrzydło drzwi nie wycina NavMesha; zaryglowane drzwi go
  zatrzymują — szarpie i odpuszcza).
- ✅ Postacie niewrogie, NPC (test 2026-12-13; edytor wg `Docs/NPC_Setup.md`: `ABP_NPC` z Look At, `DLG_NPC_Again`, `BP_NPC_Test`, `NPCRoute` w `Lvl_StalkerTest`):
  `AHorrorNPC` + `AHorrorNPCController` (`AI/`). Komendy: idź do, trasa (`AStalkerRoute`, postoje, rozglądanie,
  losowość), stój, odejdź (i zniknij), pojaw się, pokaż / ukryj, obróć się do / tyłem do gracza, patrz na punkt.
  Reakcja (Attention): Normal = gdy gracz blisko, zerka na niego głową (losowo), przy dużym kącie obraca się całym
  ciałem; Stare = gapi się cały czas; Ignore = brak reakcji. Krótkie kwestie (barki) jako napis z imieniem i głos 3D:
  przy zauważeniu gracza i gdy gracz się gapi. Rozmowa E „Talk” przez dialogi: warianty wg flag fabuły / tylko
  pierwsza rozmowa, licznik rozmów, `Event.NPC.Talked` do questów, potem wraca do tego, co robił. Dziwne zachowania:
  zniknij / pojaw się, gdy gracz nie patrzy. Głowa: `UHorrorNPCAnimInstance` + węzeł Look At w `ABP_NPC`.
  Zapis stanu (pozycja, stan, trasa, cel, tryb, rozmowy).
- ✅ Ciemność i latarka w wykrywaniu (test 2026-12-10, mapa `Lvl_StalkerTest` wg `Docs/Light_Test_Setup.md`): poziom światła przy graczu
  liczony z lamp levelu (zasięg, stożek, cienie; `UHorrorLightSubsystem`, podgląd `Horror.Light.Debug 1`);
  w ciemności stalker widzi bliżej i zauważa wolniej, włączona latarka zdradza gracza, a światło w twarz
  stalkera widać z daleka i zauważa je szybko.
- ✅ Plama światła latarki (test 2026-12-10): sprytny stalker widzi, gdzie ląduje snop latarki (np. ściana
  w pokoju obok) i idzie sprawdzić (`bNoticesLightSpots`).
- ✅ Poziomy inteligencji (test 2026-12-10): `Intelligence` — None (ręczne ustawienia) / Super Stupid /
  Stupid / Normal / Smart / Genius; preset ustawia wzrok, słuch, przeszukiwanie i kryjówki.
- ✅ Poziom trudności (test 2026-12-12, instrukcja `Docs/Difficulty_Setup.md`): wybór Easy / Normal / Hard
  po „Nowa gra”, zapisany w zapisie gry; Easy = preset inteligencji stalkera o jeden w dół, Hard = o jeden
  w górę (Genius zostaje Genius), Normal = jak ustawiony; None (ręczne wartości) bez zmian.
- ✅ Spawnowanie stalkera ze skryptu (test 2026-12-12): `Spawn Stalker` / `Spawn Stalker At` (wybrany BP
  stalkera, punkt na podłodze, trasa, aktywny od razu); od 2026-12-12 zapisywany (patrz zapis stanu niżej).
- ✅ Wychylanie z kryjówki (test 2026-12-10, strojenie `Docs/Peek_Tuning.md`): przy wyglądaniu (LPM) szersze rozglądanie; patrząc w bok
  gracz się wychyla — kamera przesuwa się w tę stronę, drzwi z tej strony uchylają się bardziej. Ryzyko:
  stalker może zobaczyć twarz w szparze (im mocniej wychylony, tym łatwiej) → idzie sprawdzić tę kryjówkę,
  a gdy jest pewien — wyciąga gracza.
- ✅ Zapis stanu stalkera (test 2026-12-12): pozycja, widoczny / ukryty, stan, trasa + punkt, cel „idź do” /
  „odejdź”, inteligencja; zespawnowane wracają po wczytaniu, usunięte zostają usunięte. Po wczytaniu stalker
  „ochłonie” (pościg / szukanie → trasa od zapisanego punktu) i przez 3 s nie widzi i nie słyszy gracza.
- 🔨 Dźwięk stalkera i muzyka zagrożenia (C++ 2026-12-12, sloty podpięte, czekają na dźwięki; instrukcja `Docs/Stalker_Audio_Setup.md`): kroki,
  oddech (głośniejszy przy szukaniu / pościgu), losowe odgłosy (spokój / szukanie / pościg), muzyka napięcia
  (stalker blisko szuka), muzyka pościgu (+ sting, wycisza się kilka s po zgubieniu), cięcie przy złapaniu,
  wyłączanie ze skryptu.
- ❌ Później: animacje (zaglądanie, atak).

## Faza 7: domknięcie gry

- ✅ Zapis / wczytanie → SaveKit podpięty (faza 0). Checkpointów nie będzie: autosave fabularny =
  zaznaczone `bAutoSave` na kroku questa (graf questa → szczegóły kroku). Wczytanie: „Kontynuuj” w menu głównym.
- ✅ Dialogi z wyborami (test 2026-12-13, instrukcja `Docs/Dialogue_Setup.md`): rozmowa przez E na postaci
  (`Start Conversation`), kamera płynnie na twarz rozmówcy z lekkim rozglądaniem kursorem, ruch zablokowany;
  tekst pisany literka po literce, opcjonalny głos na kwestię (z ust rozmówcy, tempo tekstu pod nagranie,
  automatyczne przejście dalej) albo „bełkot” przy literach; odpowiedzi myszką, klawiszami 1–9, strzałkami /
  padem; opcjonalny limit czasu na wybór (opcja „On Timeout”, np. milczenie); Esc = pauza. Telefon później
  użyje tego samego (Face Speaker wyłączone). Edytor ustawiony 2026-12-12 (`WBP_Dialogue`, `WBP_DialogueOption`,
  `DLG_Test`, `BP_TestTalker` w `Lvl_StalkerTest`).
- ✅ Monolog / napisy w trakcie gry (test 2026-12-10; instrukcje edytora `Docs/Monologue_Setup.md`,
  `Docs/Subtitle_Layout_Fix.md`): `UMonologueComponent` na kontrolerze — kwestie bohatera jako napisy (HUD Subtitle),
  opcjonalny głos, kolejka / przerwanie / tylko gdy cisza, „tylko raz” (zapisywane), sterowanie zostaje u gracza.
  Treść: `DA_Monologue_*` albo pojedyncze zdanie wpisane w polu. Odpalanie: węzły Say / Play Monologue
  (+ wersje z czekaniem), reakcja triggera zdarzeń, komentarze przedmiotów (obejrzenie, podniesienie)
  i obiektów (użycie, zamknięte), momenty questów (start, krok, koniec, porażka), akcja dialogu.
- ✅ Śmierć / game over (test 2026-12-10): `UHorrorGameFlowLibrary::GameOver` — blokada, wyciemnienie,
  HUD „Game Over”, wczytanie najnowszego zapisu (także autosave), bez zapisu restart levelu.
- ✅ Menu główne, pauza, ustawienia (test 2026-12-11; instrukcje edytora `Docs/Menu_Setup.md`, `Docs/Settings_Widget_Fix.md`):
  model zapisu = autosave + „Kontynuuj” (bez ręcznego zapisu i listy slotów; „Nowa gra” kasuje stary zapis).
  Menu główne na osobnej mapie `Lvl_MainMenu` (ciemny pokój, kamera `MenuCamera`, filtr VHS) — `AHorrorMenuGameMode`
  / `AHorrorMenuPlayerController`; pauza pod Esc (`OpenPauseMenu` / `ClosePauseMenu` na kontrolerze); ustawienia
  `UHorrorSettingsSubsystem` (GameUserSettings.ini): sterowanie i kamera (czułość, odwrócenie Y, kucanie
  przełączane, FOV, wstrząsy, bujanie), dźwięk i napisy (4 głośności przez sound mix, napisy, rozmiar), obraz
  (jasność, siła VHS + jakość / rozdzielczość / tryb okna / VSync / limit FPS z silnika). Mapy i assety:
  Project Settings → Game → Horror Template.

## Polish (przed nowymi mechanikami)

Audyt wszystkich systemów: `Docs/Polish_Audit.md` (ID punktów, priorytet, nakład, praca w edytorze). Kolejność:
1 feel pass (sam C++) → 2 animacje UI (fade'y widgetów) → 3 dźwięk (potrzebna paczka dźwięków) → 4 placeholdery
(grafika) → 5 telefon (rozładowana bateria, zegar) → 6 wydajność (wizjer aparatu) → 7 animacje.

- 🔨 Feel pass (C++ 2026-12-17, bez kroków w edytorze): oddech kamery w miejscu, mocniejszy ze strachem i po
  sprincie (PLR-1); płynny dolot / powrót przedmiotu przy oglądaniu 0,25 s (INT-1); wyciemnienie przy Nowej grze /
  Kontynuuj / powrocie do menu i wejście z czerni na starcie mapy (HUD-2, czasy w Project Settings → Game → Horror
  Template → Game Flow); błysk + migotanie lampki i lekki wstrząs przy pomyłce w skrzynce bezpieczników (PWR-2);
  Photo Brightness 1.3 (CAM); telefon w aplikacjach z przybliżeniem (Wiadomości) niżej i w prawo, żeby
  było widać dłoń (PHN-1, `ReadPose`).
- ✅ Animacje UI i fade'y (C++ 2026-12-18, test 2026-12-18, w edytorze tylko sprawdzenie nazw: `Docs/UIAnim_Setup.md`): elementy HUD
  (napis, podpowiedź interakcji, bannery telefonu i połączeń, toast dziennika, notatka, dziennik, podpowiedzi kryjówki,
  pasek oddechu, podpowiedź sterowania, Game Over 1,5 s) pojawiają się i znikają płynnie same z siebie (lista nazw w
  HUD, grafy BP bez zmian); menu i pauza z fade'em (gra rusza od razu, menu znika w 0,2 s); przejścia stron w telefonie;
  dialog wchodzi z fade'em, ▼ miga. Czasy w Project Settings → Game → Horror Template → UI Fades; węzły BP Fade In /
  Fade Out Widget (UIX-1, DLG-2, HUD-3). Podświetlenie fokusu w menu (UIX-2) jeszcze nie.
- ✅ Telefon: bateria i zegar (C++ 2026-12-18, setup w edytorze wg `Docs/PhonePolish_Setup.md` zrobiony 2026-12-18, test
  2026-12-18): rozładowany telefon (czarny ekran, przez 1,5 s ikona pustej baterii, bez aplikacji, latarki, aparatu i
  połączeń; SMS-y i telefony czekają do naładowania), ekran też zużywa baterię, ostrzeżenia 15% / 5% i przyciemniony
  ekran (PHN-2); ładowarka `AHorrorPhoneCharger` (działa tylko z prądem, telefon zostaje na niej, ok. 1%/s) i baterie
  do latarki `AHorrorBatteryPickup`; zegar chodzi od 23:40 (Project Settings → Horror Template → Phone|Clock), zapis,
  węzły Set / Advance Phone Time i akcja dialogu „Set Phone Time” (PHN-3); „typing...” czasem urywa się i wraca
  (MSG-1); debug telefonu jako udokumentowany wyjątek (PHN-4). Konsola: `Horror.Phone.SetBattery`, `Horror.Phone.SetTime`.
- ✅ Dźwięk, wersja syntetyczna (2026-12-17, test 2026-12-17): generator `SourceArt/Audio/gen_audio.py` i 40 WAV-ów (UI menu,
  telefon, wiadomości, dzwonek, aparat, skrzynka bezpieczników, włącznik, migotanie i brzęczenie lampy, latarka,
  podniesienie przedmiotu, serce, room tone, dron, tymczasowe napięcie / pościg / sting / jumpscare). Domyślne
  dźwięki w Project Settings → Game → Horror Template → Default Sounds (slot w BP ma pierwszeństwo). Nowe sloty:
  buzz wibracji telefonu, brzęczenie lampy (cichnie bez prądu), klik latarki, podniesienie przedmiotu, Play Menu
  Sound + „wstecz” na Esc. Instrukcja edytora `Docs/Audio_Setup.md`. Kroki gracza też syntetyczne (drewno: 8 chodu,
  6 biegu, lądowanie, losowane bez powtórki; beton na później; wersja 2 tego samego dnia: model kontaktu buta, rezonansu deski i pokoju), do podmiany na nagrania. Głosy, oddech stalkera,
  drzwi, kartka i kryjówka czekają na prawdziwe nagrania (AUD-1 częściowo, AUD-3, AUD-5, AUD-6, INT-4, STK-2 tymczasowo).
- 🔨 Obracanie przedmiotu na LPM (C++ 2026-12-18, setup w edytorze wg `Docs/InspectRotate_Setup.md` zrobiony 2026-12-18, czeka na test): podczas
  inspekcji przedmiot obraca się tylko przy wciśniętym LPM (przytrzymaj i ruszaj myszką), bez LPM nic się nie rusza,
  kursor ukryty, bez bezwładności; podpowiedź „Hold [LMB] to rotate” w HUD. Opcja **Require Drag To Rotate** na
  komponencie `Interaction` (wyłączona = stare obracanie samą myszką). Przy czytaniu notatki LPM dalej przewraca strony.
- 🔨 Fokus w menu i wydajność aparatu (C++ 2026-12-18, setup w edytorze wg `Docs/MenuCamPolish_Setup.md`, setup
  zrobiony 2026-12-19, otwarte problemy w `CLAUDE.md`, czeka na poprawki i test): przycisk lub wiersz ustawień z fokusem klawiatury / pada wygląda jak po najechaniu myszą, mysz
  przenosi fokus (zawsze świeci jeden element), krok strzałką / padem gra dźwięk Hover; klasa `UHorrorMenuItemWidget`
  dla `WBP_MenuButton` i wierszy ustawień (UIX-2). Aparat telefonu nie renderuje już scene capture co klatkę: wizjer
  to zwykły widok gracza, capture tylko kilka klatek po wejściu w widok i po migawce (zdjęcie ok. 0,2 s później; od
  2026-12-19 każde zdjęcie liczy światło od nowa, więc zmiana światła jest na nim widoczna);
  zapas: **Viewfinder Capture Interval** na `PhoneCamera`, konsola `Horror.Phone.CaptureInterval 1` = stare zachowanie
  do pomiaru (CAM-1). Do zrobienia: „Windowed fullscreen” w ustawieniach wchodzi na strzałki `<` `>` → poprawka
  układu `WBP_SettingChoice` wg `Docs/SettingChoice_Layout_Fix.md` (2026-12-19).

## Rozdział demo (10–15 min)

- 🔨 Rozdział demo z istniejących systemów (C++ 2026-12-19, zbudowane; mapa (część 1) i fabuła (część 2) zrobione 2026-12-19, czekają na test użytkownika w PIE; zostaje część 3 (stalker); projekt `Docs/DemoChapter_Design.md`,
  setup w edytorze po kolei: `Docs/DemoChapter_Map_Setup.md` → `Docs/DemoChapter_Story_Setup.md` →
  `Docs/DemoChapter_Stalker_Setup.md`): jedna noc w domu cioci Carol w lesie (pilnowanie domu). SMS-y i telefon,
  sąsiad Mr. Hale (NPC; zwrot: obok od lat nikt nie mieszka), mignięcia postaci, która znika, gdy się na nią patrzy,
  postać widoczna tylko na zdjęciu, sen do 02:13, wyłączenie prądu i skrzynka bezpieczników w szopie, jedno polowanie
  stalkera przy szukaniu kluczyków, ucieczka do auta → „End of Chapter One” → menu główne (zapis kasowany).
  Nowa mapa `Lvl_Demo_House` (bez World Partition, greybox). C++: trigger zdarzeń dostał listę **Actions** (prąd,
  stalker, NPC, drzwi, pokaż / ukryj aktory, tekst na ekranie, przeskok czasu, teleport, blokada, koniec rozdziału)
  i **Trigger On Story Tags** (odpala się sam, gdy flagi fabuły się zgadzają; odporny na zapis w trakcie opóźnienia);
  `EndChapter` + HUD „Chapter End” + konsola `Horror.EndChapter [keep]`; tagi rozdziału w C++ (bez ini); dźwięk
  pukania `S_Door_Knock`.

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

Przy wdrażaniu każdego punktu: sygnatury API sprawdzać w źródłach UE 5.9 (zasada z CLAUDE.md).
