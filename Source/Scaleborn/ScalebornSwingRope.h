#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ScalebornSwingRope.generated.h"

class ACharacter;
class UStaticMeshComponent;

UCLASS()
class SCALEBORN_API AScalebornSwingRope : public AActor
{
	GENERATED_BODY()

public:
	AScalebornSwingRope();
	virtual void Tick(float DeltaTime) override;
	virtual void OnConstruction(const FTransform& Transform) override;

	FVector GetGrip() const;
	double GetRopeLength() const { return RopeLength; }
	bool IsInUse() const { return Holder.IsValid(); }
	bool Claim(ACharacter& Rider);
	void Release(const ACharacter& Rider);
	void AddPracticeSupport(const FVector& LeftGround, const FVector& RightGround);

private:
	void DrawRope(const FVector& Grip);

	UPROPERTY(VisibleAnywhere, Category = "Rope")
	TObjectPtr<UStaticMeshComponent> Strand;
	UPROPERTY(EditAnywhere, Category = "Rope", meta = (ClampMin = "140", ClampMax = "2000", ForceUnits = "cm"))
	double RopeLength = 430.0;
	TWeakObjectPtr<ACharacter> Holder;
};
