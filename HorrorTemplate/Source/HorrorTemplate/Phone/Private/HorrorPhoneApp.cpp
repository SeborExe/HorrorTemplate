// Copyright Epic Games, Inc. All Rights Reserved.


#include "HorrorPhoneApp.h"
#include "HorrorPhoneComponent.h"
#include "HorrorPhone.h"
#include "Engine/World.h"

void UHorrorPhoneApp::InitApp(UHorrorPhoneComponent* InOwner)
{
	// in the .cpp: TWeakObjectPtr needs the complete component type
	OwnerPhone = InOwner;
}

UHorrorPhoneComponent* UHorrorPhoneApp::GetPhoneComponent() const
{
	return OwnerPhone.Get();
}

UWorld* UHorrorPhoneApp::GetWorld() const
{
	// the class default object has no world (keeps the Blueprint editor's world-context nodes working)
	if (HasAnyFlags(RF_ClassDefaultObject))
	{
		return nullptr;
	}

	if (const UHorrorPhoneComponent* PhoneComponent = OwnerPhone.Get())
	{
		return PhoneComponent->GetWorld();
	}

	const UObject* Outer = GetOuter();
	return Outer ? Outer->GetWorld() : nullptr;
}

void UHorrorPhoneApp::SetAppVisible(bool bNewVisible)
{
	if (bVisible == bNewVisible)
	{
		return;
	}

	bVisible = bNewVisible;

	if (UHorrorPhoneComponent* PhoneComponent = OwnerPhone.Get())
	{
		PhoneComponent->RefreshHomeScreen();
	}
}

AHorrorPhone* UHorrorPhoneApp::GetPhone() const
{
	const UHorrorPhoneComponent* PhoneComponent = OwnerPhone.Get();
	return PhoneComponent ? PhoneComponent->GetPhone() : nullptr;
}

UHorrorPhoneApp_Flashlight::UHorrorPhoneApp_Flashlight()
{
	AppId = TEXT("Flashlight");
	DisplayName = NSLOCTEXT("HorrorPhone", "FlashlightApp", "Flashlight");
}

void UHorrorPhoneApp_Flashlight::OnOpened_Implementation()
{
	if (bToggleOnOpen)
	{
		if (UHorrorPhoneComponent* PhoneComponent = GetPhoneComponent())
		{
			PhoneComponent->SetFlashlightOn(true);
		}
	}
}

bool UHorrorPhoneApp_Flashlight::HandleSelect_Implementation()
{
	if (UHorrorPhoneComponent* PhoneComponent = GetPhoneComponent())
	{
		PhoneComponent->ToggleFlashlight();
		return true;
	}

	return false;
}
