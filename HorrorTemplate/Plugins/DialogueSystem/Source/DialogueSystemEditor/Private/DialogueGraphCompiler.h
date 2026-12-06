#pragma once

#include "CoreMinimal.h"

class UDialogueAsset;
class UDialogueGraph;

/**
 * Zamienia graf edytora na dane runtime (UDialogueAsset::Nodes / StartingNodes)
 * oraz - jednorazowo - buduje graf z danych runtime dla assetow sprzed edytora grafu.
 */
struct FDialogueGraphCompiler
{
	/**
	 * Zwraca graf assetu. Jesli go nie ma - tworzy:
	 *  - z istniejacych tablic Nodes / StartingNodes (stare assety), albo
	 *  - domyslny (Start -> pusta kwestia) dla nowego assetu.
	 */
	static UDialogueGraph* EnsureGraph(UDialogueAsset* Asset);

	/**
	 * Graf -> Nodes / StartingNodes. Ustawia bledy/ostrzezenia na wezlach.
	 * @return true, jesli nie bylo bledow.
	 */
	static bool Compile(UDialogueAsset* Asset);

private:
	static void BuildGraphFromRuntimeData(UDialogueAsset* Asset, UDialogueGraph* Graph);
};
