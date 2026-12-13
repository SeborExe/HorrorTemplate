// Copyright Epic Games, Inc. All Rights Reserved.


#include "HorrorPhoneWidget.h"
#include "HorrorPhoneComponent.h"

void UHorrorPhoneWidget::SetPhoneComponent(UHorrorPhoneComponent* InPhoneComponent)
{
	// in the .cpp: TWeakObjectPtr needs the complete component type
	PhoneComponent = InPhoneComponent;
}

UHorrorPhoneComponent* UHorrorPhoneWidget::GetPhoneComponent() const
{
	return PhoneComponent.Get();
}
