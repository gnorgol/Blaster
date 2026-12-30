#pragma once

#include "CoreMinimal.h"
#include "Components/Button.h"
#include "SkinOptionButton.generated.h"

// UButton's dynamic OnClicked does not pass the sender.
UCLASS()
class USkinOptionButton : public UButton
{
	GENERATED_BODY()

public:
	void Bind(TFunction<void()> InAction)
	{
		Action = MoveTemp(InAction);
		OnClicked.AddDynamic(this, &ThisClass::ExecuteAction);
	}

private:
	TFunction<void()> Action;
	UFUNCTION()
	void ExecuteAction() { if (Action) Action(); }
};
