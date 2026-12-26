// Fill out your copyright notice in the Description page of Project Settings.


#include "ButtonJoinGame.h"
#include <MultiplayerSessionsSubsystem.h>
#include "Components/Button.h"

void UButtonJoinGame::NativeConstruct()
{
	Super::NativeConstruct();
	JoinButton->OnClicked.AddUniqueDynamic(this, &ThisClass::JoinGame);
	UCommonActivatableWidget::ActivateWidget();
}

void UButtonJoinGame::JoinGame()
{
	MultiplayerSubsystem->JoinSession(SearchResult);
}
