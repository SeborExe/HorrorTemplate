#include "Modules/ModuleManager.h"

// Wszystko rejestruje sie samo:
//  - UAssetDefinition_DialogueAsset (otwieranie edytora grafu),
//  - UDialogueGraphNode::CreateVisualWidget (wyglad wezlow),
//  - UDialogueAssetFactory (menu "Dialogue" w Content Browserze).
IMPLEMENT_MODULE(FDefaultModuleImpl, DialogueSystemEditor);
