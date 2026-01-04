#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "ScoreComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnScoreChanged, int32, NewScore, int32, Delta);

UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent))
class METAISDKSAMPLE_API UScoreComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Score")
	int32 Score = 0;

	UPROPERTY(BlueprintAssignable, Category = "Score")
	FOnScoreChanged OnScoreChanged;

	UFUNCTION(BlueprintCallable, Category = "Score")
	void AddScore(int32 Delta)
	{
		if (Delta == 0) return;
		Score = FMath::Max(0, Score + Delta);
		OnScoreChanged.Broadcast(Score, Delta);
	}

	UFUNCTION(BlueprintCallable, Category = "Score")
	void ResetScore()
	{
		const int32 Old = Score;
		Score = 0;
		OnScoreChanged.Broadcast(Score, -Old);
	}
};
