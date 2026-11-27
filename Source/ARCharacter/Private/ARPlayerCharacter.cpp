#include "ARPlayerCharacter.h"
#include "ARAbilitySystemComponent.h"
#include "ARCameraRigComponent.h"
#include "ARCharacterMovementComponent.h"
#include "ARCombatDefaults.h"
#include "ARCombatSeriesComponent.h"
#include "ARGameplayTags.h"
#include "ARInputConfig.h"
#include "ARInteractionComponent.h"
#include "ARTeams.h"
#include "Camera/CameraComponent.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "InputActionValue.h"
#include "Engine/StaticMesh.h"

AARPlayerCharacter::AARPlayerCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	TeamId = FGenericTeamId(ARTeams::Player);
	WeaponAsset = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/AR/Meshes/WeaponsElemental/SM_Sword_OneHand_Fire.SM_Sword_OneHand_Fire")));
	GrayboxColor = FLinearColor(0.15f, 0.35f, 0.75f);

	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->SetRelativeLocation(FVector(0.f, 0.f, 50.f));
	CameraBoom->bUsePawnControlRotation = true;
	CameraBoom->bDoCollisionTest = true;
	CameraBoom->ProbeSize = 14.f;
	CameraBoom->ProbeChannel = ECC_Camera;
	CameraBoom->bEnableCameraLag = true;
	CameraBoom->CameraLagSpeed = 12.f;
	CameraBoom->CameraLagMaxDistance = 120.f;
	CameraBoom->bEnableCameraRotationLag = true;
	CameraBoom->CameraRotationLagSpeed = 18.f;

	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;
	FollowCamera->SetFieldOfView(80.f);

	CameraRig = CreateDefaultSubobject<UARCameraRigComponent>(TEXT("CameraRig"));
	Interaction = CreateDefaultSubobject<UARInteractionComponent>(TEXT("Interaction"));
	CombatSeries = CreateDefaultSubobject<UARCombatSeriesComponent>(TEXT("CombatSeries"));
}

UARAbilitySet* AARPlayerCharacter::ResolveDefaultAbilitySet() const
{
	const UARCombatDefaults* Defaults = UARCombatDefaults::Get(this);
	return Defaults ? Defaults->GetWarriorAbilitySet() : nullptr;
}

void AARPlayerCharacter::BeginPlay()
{
	CameraRig->Initialize(CameraBoom, FollowCamera);

	Super::BeginPlay();

	// Starter series if nothing was authored on the component.
	if (CombatSeries->GetSeries(0).Skills.IsEmpty())
	{
		if (const UARCombatDefaults* Defaults = UARCombatDefaults::Get(this))
		{
			Defaults->ApplyStarterSeries(CombatSeries);
		}
	}
	CombatSeries->GrantSeriesAbilities(AbilitySystem);

	AbilitySystem->RegisterGameplayTagEvent(ARTags::State_Blocking, EGameplayTagEventType::NewOrRemoved)
		.AddUObject(this, &ThisClass::OnBlockingTagChanged);
	AbilitySystem->RegisterGameplayTagEvent(ARTags::State_Attacking, EGameplayTagEventType::NewOrRemoved)
		.AddUObject(this, &ThisClass::OnCombatTagChanged);
}

const UARInputConfig* AARPlayerCharacter::GetOrCreateInputConfig()
{
	if (InputConfig)
	{
		return InputConfig;
	}
	if (!RuntimeInputConfig)
	{
		RuntimeInputConfig = UARInputConfig::CreateDefault(this);
	}
	return RuntimeInputConfig;
}

void AARPlayerCharacter::AddMappingContext() const
{
	const APlayerController* PC = Cast<APlayerController>(GetController());
	const ULocalPlayer* LocalPlayer = PC ? PC->GetLocalPlayer() : nullptr;
	UEnhancedInputLocalPlayerSubsystem* Subsystem = LocalPlayer ? LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr;
	const UARInputConfig* Config = InputConfig ? InputConfig.Get() : RuntimeInputConfig.Get();
	if (Subsystem && Config && Config->MappingContext)
	{
		Subsystem->RemoveMappingContext(Config->MappingContext);
		Subsystem->AddMappingContext(Config->MappingContext, 0);
	}
}

void AARPlayerCharacter::PawnClientRestart()
{
	Super::PawnClientRestart();
	GetOrCreateInputConfig();
	AddMappingContext();
}

void AARPlayerCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(PlayerInputComponent);
	const UARInputConfig* Config = GetOrCreateInputConfig();
	if (!Input || !Config)
	{
		return;
	}

	if (const UInputAction* A = Config->FindNativeAction(ARTags::Input_Move)) Input->BindAction(A, ETriggerEvent::Triggered, this, &ThisClass::Input_Move);
	if (const UInputAction* A = Config->FindNativeAction(ARTags::Input_Look)) Input->BindAction(A, ETriggerEvent::Triggered, this, &ThisClass::Input_Look);
	if (const UInputAction* A = Config->FindNativeAction(ARTags::Input_Zoom)) Input->BindAction(A, ETriggerEvent::Triggered, this, &ThisClass::Input_Zoom);
	if (const UInputAction* A = Config->FindNativeAction(ARTags::Input_Jump))
	{
		Input->BindAction(A, ETriggerEvent::Started, this, &ThisClass::Input_JumpStarted);
		Input->BindAction(A, ETriggerEvent::Completed, this, &ThisClass::Input_JumpCompleted);
	}
	if (const UInputAction* A = Config->FindNativeAction(ARTags::Input_Sprint))
	{
		Input->BindAction(A, ETriggerEvent::Started, this, &ThisClass::Input_SprintStarted);
		Input->BindAction(A, ETriggerEvent::Completed, this, &ThisClass::Input_SprintCompleted);
	}
	if (const UInputAction* A = Config->FindNativeAction(ARTags::Input_Interact)) Input->BindAction(A, ETriggerEvent::Started, this, &ThisClass::Input_Interact);

	for (const FARInputActionBinding& Binding : Config->AbilityActions)
	{
		if (Binding.Action && Binding.InputTag.IsValid())
		{
			Input->BindAction(Binding.Action, ETriggerEvent::Started, this, &ThisClass::Input_AbilityPressed, Binding.InputTag);
			Input->BindAction(Binding.Action, ETriggerEvent::Completed, this, &ThisClass::Input_AbilityReleased, Binding.InputTag);
		}
	}

	AddMappingContext();
}

void AARPlayerCharacter::Input_Move(const FInputActionValue& Value)
{
	const FVector2D Axis = Value.Get<FVector2D>();
	if (!Controller || Axis.IsNearlyZero())
	{
		return;
	}
	const FRotator YawRotation(0.f, Controller->GetControlRotation().Yaw, 0.f);
	const FRotationMatrix Matrix(YawRotation);
	AddMovementInput(Matrix.GetUnitAxis(EAxis::X), Axis.Y);
	AddMovementInput(Matrix.GetUnitAxis(EAxis::Y), Axis.X);
}

void AARPlayerCharacter::Input_Look(const FInputActionValue& Value)
{
	// Gamepad rate scaling happens in the mapping (Scalar + ScaleByDeltaTime modifiers).
	const FVector2D Axis = Value.Get<FVector2D>();
	AddControllerYawInput(Axis.X * LookSensitivity.X);
	AddControllerPitchInput(Axis.Y * LookSensitivity.Y * (bInvertLookY ? -1.f : 1.f));
}

void AARPlayerCharacter::Input_Zoom(const FInputActionValue& Value)
{
	CameraRig->AddZoomInput(Value.Get<float>());
}

void AARPlayerCharacter::Input_JumpStarted(const FInputActionValue& Value)
{
	if (IsAlive())
	{
		Jump();
	}
}

void AARPlayerCharacter::Input_JumpCompleted(const FInputActionValue& Value)
{
	StopJumping();
}

void AARPlayerCharacter::Input_SprintStarted(const FInputActionValue& Value)
{
	if (UARCharacterMovementComponent* Move = Cast<UARCharacterMovementComponent>(GetCharacterMovement()))
	{
		Move->SetWantsToSprint(true);
	}
}

void AARPlayerCharacter::Input_SprintCompleted(const FInputActionValue& Value)
{
	if (UARCharacterMovementComponent* Move = Cast<UARCharacterMovementComponent>(GetCharacterMovement()))
	{
		Move->SetWantsToSprint(false);
	}
}

void AARPlayerCharacter::Input_Interact(const FInputActionValue& Value)
{
	if (IsAlive())
	{
		Interaction->Interact();
	}
}

void AARPlayerCharacter::Input_AbilityPressed(FGameplayTag InputTag)
{
	AbilitySystem->AbilityInputTagPressed(InputTag);
}

void AARPlayerCharacter::Input_AbilityReleased(FGameplayTag InputTag)
{
	AbilitySystem->AbilityInputTagReleased(InputTag);
}

void AARPlayerCharacter::OnBlockingTagChanged(const FGameplayTag Tag, int32 NewCount)
{
	// Blocking = combat stance: face the camera direction and strafe.
	UCharacterMovementComponent* Move = GetCharacterMovement();
	const bool bStance = NewCount > 0;
	Move->bOrientRotationToMovement = !bStance;
	Move->bUseControllerDesiredRotation = bStance;
	CameraRig->SetCombatFraming(bStance);
}

void AARPlayerCharacter::OnCombatTagChanged(const FGameplayTag Tag, int32 NewCount)
{
	if (NewCount > 0)
	{
		CameraRig->SetCombatFraming(true);
	}
	else if (!AbilitySystem->HasMatchingGameplayTag(ARTags::State_Blocking))
	{
		CameraRig->SetCombatFraming(false);
	}
}
