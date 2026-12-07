// Quest System plugin

#include "QuestSettings.h"

#include "QuestDatabase.h"

UQuestDatabase* UQuestSettings::GetQuestDatabase() const
{
	return QuestDatabase.IsNull() ? nullptr : QuestDatabase.LoadSynchronous();
}
