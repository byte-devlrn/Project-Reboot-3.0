#pragma once

#include "FortGameModeAthena.h"
#include "OnlineReplStructs.h"
#include "FortAthenaAIBotController.h"
#include "BuildingContainer.h"
#include "botnames.h"
#include "NetDriver.h"
#include "GameplayStatics.h"
#include <algorithm>
#include <cmath>

class BotPOI
{
	FVector CenterLocation;
	FVector Range; // this just has to be FVector2D
};

class BotPOIEncounter
{
public:
	int NumChestsSearched;
	int NumAmmoBoxesSearched;
	int NumPlayersEncountered;
};

class PlayerBot
{
public:
	static inline UClass* PawnClass = nullptr;
	static inline UClass* ControllerClass = nullptr;

	AController* Controller = nullptr; // This can be 1. AFortAthenaAIBotController OR AFortPlayerControllerAthena
	bool bIsAthenaController = false;
	AFortPlayerPawnAthena* Pawn = nullptr;
	AFortPlayerStateAthena* PlayerState = nullptr;
	BotPOIEncounter currentBotEncounter;
	int TotalPlayersEncountered;
	std::vector<BotPOI> POIsTraveled;
	float NextJumpTime = 1.0f;

	// "Bots mode" state (see Bots::Tick)
	float ThankAtTime = -1.f;
	float JumpAtTime = -1.f;

	// Landing after the bus (the server drives the fall, bots have no client to do it)
	bool bInAir = false;
	bool bWasInAircraft = false;
	bool bChuteOpen = false;
	float AirStartTime = 0.f;
	float NextGroundProbeTime = 0.f;
	float NextDecisionTime = 0.f;
	float MoveYaw = 0.f;
	bool bMoving = false;
	bool bThanked = false;
	bool bJumped = false;
	bool bTriedEnterAircraft = false;
	bool bMovementWoken = false;
	bool bUseTeleport = false;
	bool bHasBaseline = false;
	float LastX = 0.f, LastY = 0.f;

	void OnPlayerEncountered()
	{
		currentBotEncounter.NumPlayersEncountered++;
		TotalPlayersEncountered++;
	}

	void MoveToNewPOI()
	{

	}

	static bool ShouldUseAIBotController()
	{
		return false;
		return Fortnite_Version >= 11 && Engine_Version < 500;
	}

	static void InitializeBotClasses()
	{
		static auto BlueprintGeneratedClassClass = FindObject<UClass>(L"/Script/Engine.BlueprintGeneratedClass");

		if (!ShouldUseAIBotController())
		{
			PawnClass = FindObject<UClass>(L"/Game/Athena/PlayerPawn_Athena.PlayerPawn_Athena_C");
			ControllerClass = AFortPlayerControllerAthena::StaticClass();
		}
		else
		{
			PawnClass = LoadObject<UClass>(L"/Game/Athena/AI/Phoebe/BP_PlayerPawn_Athena_Phoebe.BP_PlayerPawn_Athena_Phoebe_C", BlueprintGeneratedClassClass);
			// ControllerClass = PawnClass->CreateDefaultObject()->GetAIControllerClass();
		}

		if (/* !ControllerClass
			|| */ !PawnClass
			)
		{
			LOG_ERROR(LogBots, "Failed to find a class for the bots!");
			return;
		}
	}

	static bool IsReadyToSpawnBot()
	{
		return PawnClass;
	}

	// Set to false to disable random epic pickaxes completely (false = stable, true crashes the host while spawning bots)
	static inline const bool bEnableEpicPickaxes = false;

	// Crash-isolation switches (7.40). Turn them on ONE by one after the host is stable.
	static inline const bool bBotsEquipPickaxe = false;   // AddPickaxeToInventory + ServerExecuteInventoryItemHook
	static inline const bool bBotsRandomHero = false;     // false = always the default known-good HID
	static inline const bool bBotsApplyCosmetics = true;  // ApplyHID

	// Pickaxes the bots may use. If this list is empty, ALL epic pickaxes are used.
	// To add more, look at the "Pickaxe in game: <name> rarity=<n>" lines in host.log and copy the name here.
	static inline const std::vector<std::string> AllowedPickaxes = {
		"Pickaxe_ID_015_HolidayCandyCane", // Candy Axe
		"Pickaxe_ID_013_Teslacoil",
		"Pickaxe_ID_016_Disco",
		"Pickaxe_ID_017_Shark",
		"Pickaxe_ID_018_Anchor",
		"Pickaxe_ID_020_Keg",
		"Pickaxe_ID_033_PotOfGold",
		"Pickaxe_ID_041_PajamaParty",
		"Pickaxe_ID_043_OrbitingPlanets",
		"Pickaxe_ID_050_Graffiti",
		"Pickaxe_ID_104_Cowgirl",
		"Pickaxe_ID_110_Vampire",
	};

	// If the host crashes right after a line "Bot pickaxe: <name>", put that <name> here.
	static inline const std::vector<std::string> BadPickaxes = {
		// "Pickaxe_ID_088_PSBurnout",
	};

	void PickRandomEpicPickaxe()
	{
		if (!bEnableEpicPickaxes)
			return;

		auto FortPlayerController = Cast<AFortPlayerController>(Controller);

		if (!FortPlayerController)
			return;

		auto Loadout = FortPlayerController->GetCosmeticLoadout();

		if (!Loadout)
		{
			LOG_WARN(LogBots, "No cosmetic loadout found for bot pickaxe!");
			return;
		}

		static std::vector<UObject*> EpicPickaxes;
		static bool bScanned = false;

		if (!bScanned)
		{
			bScanned = true;

			static auto PickaxeClass = FindObject<UClass>(L"/Script/FortniteGame.AthenaPickaxeItemDefinition");

			if (PickaxeClass)
			{
				auto AllPickaxes = GetAllObjectsOfClass(PickaxeClass);

				for (auto Pickaxe : AllPickaxes)
				{
					if (!Pickaxe || !Pickaxe->GetName().starts_with("Pickaxe_ID"))
						continue;

					static auto RarityOffset = Pickaxe->GetOffset("Rarity", false);

					if (RarityOffset == -1)
						continue;

					const uint8_t Rarity = Pickaxe->Get<uint8_t>(RarityOffset);
					LOG_INFO(LogBots, "Pickaxe in game: {} rarity={}", Pickaxe->GetName(), (int)Rarity);

					const bool bAllowed = AllowedPickaxes.empty()
						? (Rarity == 3) // 3 = Epic
						: std::find(AllowedPickaxes.begin(), AllowedPickaxes.end(), Pickaxe->GetName()) != AllowedPickaxes.end();

					if (!bAllowed)
						continue;

					if (std::find(BadPickaxes.begin(), BadPickaxes.end(), Pickaxe->GetName()) != BadPickaxes.end())
						continue;

					// only normal pickaxes: must have a valid WeaponDefinition named WID_Harvest_Pickaxe*
					static auto WeaponDefinitionOffset = FindOffsetStruct("/Script/FortniteGame.AthenaPickaxeItemDefinition", "WeaponDefinition", false);

					if (WeaponDefinitionOffset == -1)
						continue;

					auto WeaponDefinition = Pickaxe->Get<UObject*>(WeaponDefinitionOffset);

					if (!WeaponDefinition || !WeaponDefinition->GetName().starts_with("WID_Harvest_Pickaxe"))
						continue;

					EpicPickaxes.push_back(Pickaxe);
					LOG_INFO(LogBots, "Epic pickaxe for bots: {} ({})", Pickaxe->GetName(), WeaponDefinition->GetName());
				}
			}

			LOG_INFO(LogBots, "Found {} epic pickaxes for bots", EpicPickaxes.size());
		}

		if (!EpicPickaxes.empty())
		{
			auto Chosen = EpicPickaxes[std::rand() % EpicPickaxes.size()];
			LOG_INFO(LogBots, "Bot pickaxe: {}", Chosen->GetName());
			Loadout->GetPickaxe() = Chosen;
		}
	}

	void SetupInventory()
	{
		auto GameState = Cast<AFortGameStateAthena>(GetWorld()->GetGameState());
		auto GameMode = Cast<AFortGameModeAthena>(GetWorld()->GetGameMode());

		if (!ShouldUseAIBotController()) // TODO REWRITE
		{
			AFortInventory** Inventory = nullptr;

			if (auto FortPlayerController = Cast<AFortPlayerController>(Controller))
			{
				Inventory = &FortPlayerController->GetWorldInventory();
			}
			else
			{
				if (auto FortAthenaAIBotController = Cast<AFortAthenaAIBotController>(Controller))
				{
					static auto InventoryOffset = Controller->GetOffset("Inventory");
					Inventory = Controller->GetPtr<AFortInventory*>(InventoryOffset);
				}
			}

			if (!Inventory)
			{
				LOG_ERROR(LogBots, "No inventory pointer!");

				Pawn->K2_DestroyActor();
				Controller->K2_DestroyActor();
				return;
			}

			static auto FortInventoryClass = FindObject<UClass>(L"/Script/FortniteGame.FortInventory"); // AFortInventory::StaticClass()
			*Inventory = GetWorld()->SpawnActor<AFortInventory>(FortInventoryClass, FTransform{}, CreateSpawnParameters(ESpawnActorCollisionHandlingMethod::AlwaysSpawn, false, Controller));

			if (!*Inventory)
			{
				LOG_ERROR(LogBots, "Failed to spawn Inventory!");

				Pawn->K2_DestroyActor();
				Controller->K2_DestroyActor();
				return;
			}

			(*Inventory)->GetInventoryType() = EFortInventoryType::World;

			if (auto FortPlayerController = Cast<AFortPlayerController>(Controller))
			{
				static auto bHasInitializedWorldInventoryOffset = FortPlayerController->GetOffset("bHasInitializedWorldInventory");
				FortPlayerController->Get<bool>(bHasInitializedWorldInventoryOffset) = true;
			}

			// if (false)
			{
				if (Inventory)
				{
					auto& StartingItems = GameMode->GetStartingItems();

					for (int i = 0; i < StartingItems.Num(); ++i)
					{
						auto& StartingItem = StartingItems.at(i, FItemAndCount::GetStructSize());

						// TODO: Check if it is FortSmartBuildingItemDefinition

						if (!StartingItem.GetItem())
							continue;

						(*Inventory)->AddItem(StartingItem.GetItem(), nullptr, StartingItem.GetCount());
					}

					if (bBotsEquipPickaxe)
					{
						if (auto FortPlayerController = Cast<AFortPlayerController>(Controller))
						{
							PickRandomEpicPickaxe();
							UFortItem* PickaxeInstance = FortPlayerController->AddPickaxeToInventory();

							if (PickaxeInstance && PickaxeInstance->GetItemEntry())
							{
								FortPlayerController->ServerExecuteInventoryItemHook(FortPlayerController, PickaxeInstance->GetItemEntry()->GetItemGuid());
							}
						}
					}

					(*Inventory)->Update();
				}
			}
		}
	}

	void PickRandomLoadout()
	{
		if (!PlayerState)
			return;

		UFortItemDefinition* HeroType = FindObject<UFortItemDefinition>(L"/Game/Athena/Heroes/HID_030_Athena_Commando_M_Halloween.HID_030_Athena_Commando_M_Halloween");

		if (bBotsRandomHero)
		{
			static auto HeroTypeClass = FindObject<UClass>(L"/Script/FortniteGame.FortHeroType");
			std::vector<UFortItemDefinition*> AthenaHeroTypes;

			if (HeroTypeClass)
			{
				auto AllHeroTypes = GetAllObjectsOfClass(HeroTypeClass);

				for (int i = 0; i < AllHeroTypes.size(); ++i)
				{
					auto CurrentHeroType = (UFortItemDefinition*)AllHeroTypes.at(i);

					if (CurrentHeroType && CurrentHeroType->GetPathName().starts_with("/Game/Athena/Heroes/"))
						AthenaHeroTypes.push_back(CurrentHeroType);
				}
			}

			if (AthenaHeroTypes.size())
				HeroType = AthenaHeroTypes.at(std::rand() % AthenaHeroTypes.size());
		}

		if (!HeroType)
		{
			LOG_WARN(LogBots, "No HeroType found for bot!");
			return;
		}

		static auto HeroTypeOffset = PlayerState->GetOffset("HeroType");
		PlayerState->Get(HeroTypeOffset) = HeroType;
	}

	void ApplyCosmeticLoadout()
	{
		if (!PlayerState || !Pawn)
			return;

		static auto HeroTypeOffset = PlayerState->GetOffset("HeroType");
		const auto CurrentHeroType = PlayerState->Get(HeroTypeOffset);

		if (!CurrentHeroType)
		{
			LOG_WARN(LogBots, "CurrentHeroType called with an invalid HeroType!");
			return;
		}

		ApplyHID(Pawn, CurrentHeroType, true);
	}

	void SetName(const FString& NewName)
	{
		if (// true ||
			Fortnite_Version < 9
			)
		{
			if (auto PlayerController = Cast<APlayerController>(Controller))
			{
				PlayerController->ServerChangeName(NewName);
			}
		}
		else
		{
			auto GameMode = Cast<AFortGameModeAthena>(GetWorld()->GetGameMode());
			GameMode->ChangeName(Controller, NewName, true);
		}

		PlayerState->OnRep_PlayerName(); // ?
	}

	FString GetRandomName()
	{
		static int CurrentBotNum = 1;
		std::wstring BotNumWStr;
		FString NewName;

		if (Fortnite_Version < 9)
		{
			BotNumWStr = std::to_wstring(CurrentBotNum++);
			NewName = (L"RebootBot" + BotNumWStr).c_str();
		}
		else
		{
			if (Fortnite_Version < 11 || PlayerBotNames.empty())
			{
				BotNumWStr = std::to_wstring(CurrentBotNum++ + 200);
				NewName = (std::format(L"Anonymous[{}]", BotNumWStr)).c_str();
			}
			else
			{
				NewName = PlayerBotNames.back();
				PlayerBotNames.pop_back();
			}
		}

		return NewName;
	}

	void Initialize(const FTransform& SpawnTransform, AActor* InSpawnLocator)
	{
		auto GameState = Cast<AFortGameStateAthena>(GetWorld()->GetGameState());
		auto GameMode = Cast<AFortGameModeAthena>(GetWorld()->GetGameMode());

		if (!IsReadyToSpawnBot())
		{
			LOG_ERROR(LogBots, "We are not prepared to spawn a bot!");
			return;
		}

		if (!ShouldUseAIBotController())
		{
			Controller = GetWorld()->SpawnActor<AController>(ControllerClass);
			Pawn = GetWorld()->SpawnActor<AFortPlayerPawnAthena>(PawnClass, SpawnTransform, CreateSpawnParameters(ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn));
			PlayerState = Cast<AFortPlayerStateAthena>(Controller->GetPlayerState());
		}
		else
		{
			Pawn = GameMode->GetServerBotManager()->GetCachedBotMutator()->SpawnBot(PawnClass, InSpawnLocator, SpawnTransform.Translation, SpawnTransform.Rotation.Rotator(), false);

			if (Fortnite_Version < 17)
				Controller = Cast<AFortAthenaAIBotController>(Pawn->GetController());
			else
				Controller = GetWorld()->SpawnActor<AFortAthenaAIBotController>(Pawn->GetAIControllerClass());

			PlayerState = Cast<AFortPlayerStateAthena>(Controller->GetPlayerState());
		}

		if (!Controller || !Pawn || !PlayerState)
		{
			LOG_ERROR(LogBots, "Failed to spawn controller, pawn or playerstate ({} {})!", bool(__int64(Controller)), bool(__int64(Pawn)), bool(__int64(Controller->GetPlayerState())));
			return;
		}

		bIsAthenaController = Cast<AFortPlayerControllerAthena>(Controller) != nullptr;

		PlayerState->SetIsBot(true);

		if (Controller->GetPawn() != Pawn)
		{
			Controller->Possess(Pawn);
		}

		FString BotNewName = GetRandomName();
		
		LOG_INFO(LogBots, "BotNewName: {}", BotNewName.ToString());
		SetName(BotNewName);

		PlayerState->GetTeamIndex() = GameMode->Athena_PickTeamHook(GameMode, 0, Controller);

		static auto SquadIdOffset = PlayerState->GetOffset("SquadId", false);

		if (SquadIdOffset != -1)
			PlayerState->GetSquadId() = PlayerState->GetTeamIndex() - NumToSubtractFromSquadId;

		GameState->AddPlayerStateToGameMemberInfo(PlayerState);

		Pawn->SetHealth(100);
		Pawn->SetMaxHealth(100);

		auto PlayerAbilitySet = GetPlayerAbilitySet();
		auto AbilitySystemComponent = PlayerState->GetAbilitySystemComponent();

		if (PlayerAbilitySet && AbilitySystemComponent)
		{
			PlayerAbilitySet->GiveToAbilitySystem(AbilitySystemComponent);
		}

		LOG_INFO(LogBots, "[BotStep] abilities done");
		SetupInventory();
		LOG_INFO(LogBots, "[BotStep] inventory done");
		PickRandomLoadout();
		LOG_INFO(LogBots, "[BotStep] hero done");

		if (bBotsApplyCosmetics)
			ApplyCosmeticLoadout();

		LOG_INFO(LogBots, "[BotStep] cosmetics done");

		if (!ShouldUseAIBotController())
		{
			++GameState->GetPlayersLeft();
			GameState->OnRep_PlayersLeft();
		}

		if (auto FortPlayerControllerAthena = Cast<AFortPlayerControllerAthena>(Controller))
		{
			GameMode->GetAlivePlayers().Add(FortPlayerControllerAthena);
		}

		LOG_INFO(LogDev, "Finished spawning bot!")
	}
};

static inline std::vector<PlayerBot> AllPlayerBotsToTick;

namespace Bots
{
	static AController* SpawnBot(FTransform SpawnTransform, AActor* InSpawnLocator)
	{
		auto playerBot = PlayerBot();
		playerBot.Initialize(SpawnTransform, InSpawnLocator);
		AllPlayerBotsToTick.push_back(playerBot);
		return playerBot.Controller;
	}

	// ---------------------------------------------------------------------------------------------
	// BOTS MODE
	// Enabled by launching the host with  -bots=<N>  (max 99), e.g. -bots=99
	// The bots are spawned (a few per tick) during Warmup, as soon as the first human is connected.
	// ---------------------------------------------------------------------------------------------
	static inline bool bBotsModeInitialized = false;
	static inline bool bBotsMode = false;
	static inline int BotsToSpawnRemaining = 0;
	static inline int BotSpawnFailures = 0;
	static inline float NextSpawnBatchTime = 0.f;
	static inline float AircraftStartTime = -1.f;

	static bool IsBotsMode()
	{
		if (!bBotsModeInitialized)
		{
			bBotsModeInitialized = true;

			std::string CommandLine = GetCommandLineA();
			auto Pos = CommandLine.find("-bots=");

			if (Pos != std::string::npos)
			{
				int Amount = std::atoi(CommandLine.c_str() + Pos + 6);
				Amount = (std::clamp)(Amount, 0, 99);

				if (Amount > 0)
				{
					bBotsMode = true;
					BotsToSpawnRemaining = Amount;
					LOG_INFO(LogBots, "Bots mode enabled, bots to spawn: {}", Amount);
				}
			}
		}

		return bBotsMode && !Globals::bCreative;
	}

	// Returns how many bots were actually spawned.
	static int SpawnBotsAtPlayerStarts(int AmountOfBots)
	{
		static auto FortPlayerStartCreativeClass = FindObject<UClass>(L"/Script/FortniteGame.FortPlayerStartCreative");
		static auto FortPlayerStartWarmupClass = FindObject<UClass>(L"/Script/FortniteGame.FortPlayerStartWarmup");
		TArray<AActor*> PlayerStarts = UGameplayStatics::GetAllActorsOfClass(GetWorld(), Globals::bCreative ? FortPlayerStartCreativeClass : FortPlayerStartWarmupClass);

		int ActorsNum = PlayerStarts.Num();

		if (ActorsNum == 0)
		{
			LOG_ERROR(LogBots, "No player starts found to spawn bots at!");
			return 0;
		}

		int Spawned = 0;

		for (int i = 0; i < AmountOfBots; ++i)
		{
			AActor* PlayerStart = PlayerStarts.at(std::rand() % ActorsNum);

			if (!PlayerStart)
				continue;

			auto Transform = PlayerStart->GetTransform();
			Transform.Translation.X += (std::rand() % 1200) - 600; // spread them out a bit
			Transform.Translation.Y += (std::rand() % 1200) - 600;
			Transform.Translation.Z += 30;

			if (SpawnBot(Transform, PlayerStart))
				Spawned++;
		}

		PlayerStarts.Free();

		return Spawned;
	}

	static AActor* GetAircraft(AFortGameStateAthena* GameState)
	{
		static auto AircraftsOffset = GameState->GetOffset("Aircrafts", false);

		if (AircraftsOffset == -1)
		{
			static auto AircraftOffset = GameState->GetOffset("Aircraft");
			return GameState->Get<AActor*>(AircraftOffset);
		}

		auto Aircrafts = GameState->GetPtr<TArray<AActor*>>(AircraftsOffset);
		return Aircrafts->Num() > 0 ? Aircrafts->at(0) : nullptr;
	}

	static void BotWalk(AController* Controller, APawn* Pawn, float Yaw)
	{
		static auto SetControlRotationFn = FindObject<UFunction>(L"/Script/Engine.Controller.SetControlRotation");
		static auto AddMovementInputFn = FindObject<UFunction>(L"/Script/Engine.Pawn.AddMovementInput");

		if (!SetControlRotationFn || !AddMovementInputFn)
			return;

		const float Rad = Yaw * 3.14159265f / 180.f;

		struct { FVector WorldDirection; float ScaleValue; bool bForce; } AddMovementInputParams{ FVector(std::cos(Rad), std::sin(Rad), 0), 1.f, false };

		Pawn->ProcessEvent(AddMovementInputFn, &AddMovementInputParams);
	}

	static void BotLook(AController* Controller, float Yaw)
	{
		static auto SetControlRotationFn = FindObject<UFunction>(L"/Script/Engine.Controller.SetControlRotation");

		if (!SetControlRotationFn)
			return;

		FRotator NewRotation{};
		NewRotation.Yaw = Yaw;

		Controller->ProcessEvent(SetControlRotationFn, &NewRotation);
	}

	static void BotWakeMovement(APawn* Pawn)
	{
		static auto SetMovementModeFn = FindObject<UFunction>(L"/Script/Engine.CharacterMovementComponent.SetMovementMode");
		static auto CharacterMovementOffset = Pawn->GetOffset("CharacterMovement", false);

		if (!SetMovementModeFn || CharacterMovementOffset == -1)
			return;

		auto Movement = Pawn->Get<UObject*>(CharacterMovementOffset);

		if (!Movement)
			return;

		struct { uint8_t NewMovementMode; uint8_t NewCustomMode; } Params{ 3, 0 }; // 3 = MOVE_Falling
		Movement->ProcessEvent(SetMovementModeFn, &Params);
	}

	static void BotTeleportStep(APawn* Pawn, float Yaw, float Distance)
	{
		static auto TeleportFn = FindObject<UFunction>(L"/Script/Engine.Actor.K2_TeleportTo");

		if (!TeleportFn)
			return;

		auto Loc = Pawn->GetActorLocation();
		const float Rad = Yaw * 3.14159265f / 180.f;

		FRotator Rot{};
		Rot.Yaw = Yaw;

		struct { FVector DestLocation; FRotator DestRotation; bool ReturnValue; } Params{
			FVector(Loc.X + std::cos(Rad) * Distance, Loc.Y + std::sin(Rad) * Distance, Loc.Z), Rot, false };

		Pawn->ProcessEvent(TeleportFn, &Params);
	}

	// ---------------------------------------------------------------------------------------------
	// LANDING: skydive -> parachute (with contrail) -> ground
	// ---------------------------------------------------------------------------------------------
	static constexpr float SkydiveFallSpeed = 2500.f;
	static constexpr float ChuteFallSpeed = 800.f;
	static constexpr float ChuteDeployHeight = 3500.f;   // above whatever is below the bot
	static constexpr float ForwardAirSpeed = 500.f;      // drift towards the island center
	static constexpr float MaxAirSeconds = 90.f;
	static constexpr float MinAltitude = -3000.f;        // safety net over water

	// Moves the pawn with collision sweep. Returns true if something stopped it before the destination.
	static bool BotSweepTo(APawn* Pawn, const FVector& Destination)
	{
		static auto SetLocationFn = FindObject<UFunction>(L"/Script/Engine.Actor.K2_SetActorLocation");
		static int SweepOffset = FindOffsetStruct("/Script/Engine.Actor.K2_SetActorLocation", "bSweep", false);
		static int TeleportOffset = FindOffsetStruct("/Script/Engine.Actor.K2_SetActorLocation", "bTeleport", false);

		if (!SetLocationFn || SweepOffset <= 0 || TeleportOffset <= 0)
			return false;

		alignas(16) uint8_t Params[1024]{};
		*(FVector*)Params = Destination;
		*(bool*)(Params + SweepOffset) = true;
		*(bool*)(Params + TeleportOffset) = true;

		Pawn->ProcessEvent(SetLocationFn, Params);

		return Pawn->GetActorLocation().Z > Destination.Z + 20.f;
	}

	static void BotSetAirFlag(APawn* Pawn, const char* PropertyName, const wchar_t* OnRepName, bool bValue)
	{
		const int Offset = Pawn->GetOffset(PropertyName, false);

		if (Offset == -1)
			return;

		Pawn->SetBitfieldValue(Offset, GetFieldMask(Pawn->GetProperty(PropertyName)), bValue);

		if (auto OnRepFn = FindObject<UFunction>(OnRepName))
		{
			uint8_t Params[16]{};
			*(bool*)Params = !bValue; // some versions pass the old value
			Pawn->ProcessEvent(OnRepFn, Params);
		}
	}

	// Gives the bot pawn a glider and a random contrail so they are visible while it drops.
	static void BotApplyAirCosmetics(APawn* Pawn)
	{
		static int LoadoutOffset = Pawn->GetOffset("CosmeticLoadout", false);
		static int GliderOffset = FindOffsetStruct("/Script/FortniteGame.FortAthenaLoadout", "Glider", false);
		static int ContrailOffset = FindOffsetStruct("/Script/FortniteGame.FortAthenaLoadout", "SkyDiveContrail", false);

		if (LoadoutOffset == -1)
			return;

		auto Loadout = Pawn->GetPtr<uint8_t>(LoadoutOffset);

		if (GliderOffset > 0 && !*(UObject**)(Loadout + GliderOffset))
		{
			static auto DefaultGlider = FindObject(L"/Game/Athena/Items/Cosmetics/Gliders/DefaultGlider.DefaultGlider");

			if (DefaultGlider)
				*(UObject**)(Loadout + GliderOffset) = DefaultGlider;
		}

		if (ContrailOffset > 0)
		{
			static std::vector<UObject*> Contrails;
			static bool bScanned = false;

			if (!bScanned)
			{
				bScanned = true;

				if (auto ContrailClass = FindObject<UClass>(L"/Script/FortniteGame.AthenaSkyDiveContrailItemDefinition"))
				{
					for (auto Contrail : GetAllObjectsOfClass(ContrailClass))
					{
						if (Contrail && !Contrail->GetName().starts_with("Default__"))
							Contrails.push_back(Contrail);
					}
				}

				LOG_INFO(LogBots, "Contrails available for bots: {}", Contrails.size());
			}

			if (!Contrails.empty())
				*(UObject**)(Loadout + ContrailOffset) = Contrails[std::rand() % Contrails.size()];
		}

		if (auto OnRepFn = FindObject<UFunction>(L"/Script/FortniteGame.FortPlayerPawn.OnRep_CosmeticLoadout"))
			Pawn->ProcessEvent(OnRepFn);
	}

	static void BotStartLanding(PlayerBot& Bot, APawn* Pawn, float Now)
	{
		Bot.bInAir = true;
		Bot.bChuteOpen = false;
		Bot.AirStartTime = Now;
		Bot.NextGroundProbeTime = Now + 1.f;

		BotApplyAirCosmetics(Pawn);
		BotSetAirFlag(Pawn, "bIsSkydiving", L"/Script/FortniteGame.FortPlayerPawn.OnRep_IsSkydiving", true);
	}

	static void BotTickLanding(PlayerBot& Bot, APawn* Pawn, float Now, float Dt)
	{
		const FVector Location = Pawn->GetActorLocation();

		// Diagnostics for the first 3 bots that jump: where are they every second?
		static std::vector<APawn*> Watched;

		if (Watched.size() < 3 && std::find(Watched.begin(), Watched.end(), Pawn) == Watched.end())
			Watched.push_back(Pawn);

		if (std::find(Watched.begin(), Watched.end(), Pawn) != Watched.end() && (int)(Now - Bot.AirStartTime) != (int)(Now - Dt - Bot.AirStartTime))
			LOG_INFO(LogBots, "[Landing] pawn={} t={} X={} Y={} Z={} chute={}", __int64(Pawn), Now - Bot.AirStartTime, Location.X, Location.Y, Location.Z, Bot.bChuteOpen);

		if (!Bot.bChuteOpen && Now >= Bot.NextGroundProbeTime)
		{
			Bot.NextGroundProbeTime = Now + 0.25f;

			// Look for ground below: sweep down and go straight back (same tick, so clients never see it).
			const bool bGroundClose = BotSweepTo(Pawn, FVector(Location.X, Location.Y, Location.Z - ChuteDeployHeight));
			static auto TeleportFn = FindObject<UFunction>(L"/Script/Engine.Actor.K2_TeleportTo");

			if (TeleportFn)
			{
				struct { FVector DestLocation; FRotator DestRotation; bool ReturnValue; } Params{ Location, FRotator(), false };
				Pawn->ProcessEvent(TeleportFn, &Params);
			}

			if (bGroundClose)
			{
				Bot.bChuteOpen = true;
				BotSetAirFlag(Pawn, "bIsParachuteOpen", L"/Script/FortniteGame.FortPlayerPawn.OnRep_IsParachuteOpen", true);
			}
		}

		const float Fall = (Bot.bChuteOpen ? ChuteFallSpeed : SkydiveFallSpeed) * Dt;
		const float Distance = std::sqrt(Location.X * Location.X + Location.Y * Location.Y);
		const float Forward = Distance > 1000.f ? ForwardAirSpeed * Dt : 0.f;

		FVector Next(Location.X, Location.Y, Location.Z - Fall);

		if (Forward > 0.f)
		{
			Next.X -= Location.X / Distance * Forward;
			Next.Y -= Location.Y / Distance * Forward;
		}

		const bool bHitSomething = BotSweepTo(Pawn, Next);

		if (bHitSomething || Next.Z < MinAltitude || Now - Bot.AirStartTime > MaxAirSeconds)
		{
			LOG_INFO(LogBots, "[Landing] END pawn={} hit={} Z={} seconds={}", __int64(Pawn), bHitSomething, Pawn->GetActorLocation().Z, Now - Bot.AirStartTime);
			Bot.bInAir = false;
			Bot.bMoving = false;
			Bot.bHasBaseline = false;
			Bot.NextDecisionTime = Now + 2.f + (std::rand() % 30) / 10.f;

			BotSetAirFlag(Pawn, "bIsSkydiving", L"/Script/FortniteGame.FortPlayerPawn.OnRep_IsSkydiving", false);
			BotSetAirFlag(Pawn, "bIsParachuteOpen", L"/Script/FortniteGame.FortPlayerPawn.OnRep_IsParachuteOpen", false);
			BotWakeMovement(Pawn);
		}
	}

	// Server time at which the bus stops letting players stay on board (where AFK players get dropped).
	static float GetBusDropEndTime(AActor* Aircraft)
	{
		static int DropEndTimeOffset = Aircraft->GetOffset("DropEndTime", false);
		return DropEndTimeOffset == -1 ? -1.f : Aircraft->Get<float>(DropEndTimeOffset);
	}

	static void Tick()
	{
		const bool bBotsModeEnabled = IsBotsMode();

		if (!bBotsModeEnabled && AllPlayerBotsToTick.size() == 0)
			return;

		auto World = GetWorld();

		if (!World)
			return;

		auto GameState = Cast<AFortGameStateAthena>(World->GetGameState());
		auto GameMode = Cast<AFortGameModeAthena>(World->GetGameMode());

		if (!GameState || !GameMode)
			return;

		const auto Phase = GameState->GetGamePhase();
		const float Now = UGameplayStatics::GetTimeSeconds(World);

		static float LastFrameTime = Now;
		const float Dt = (std::min)(Now - LastFrameTime, 0.1f);
		LastFrameTime = Now;

		// One-time POI dump (send host.log after this)
		static bool bPoiDumped = false;

		if (false && bBotsModeEnabled && !bPoiDumped && Phase == EAthenaGamePhase::Warmup) // POI dump disabled (all positions were 0)
		{
			bPoiDumped = true;

			static auto PoiVolumeClass = FindObject<UClass>(L"/Script/FortniteGame.FortPoiVolume");

			if (PoiVolumeClass)
			{
				auto Pois = UGameplayStatics::GetAllActorsOfClass(World, PoiVolumeClass);
				LOG_INFO(LogBots, "POI DUMP: {} volumes", Pois.Num());

				for (int i = 0; i < Pois.Num(); ++i)
				{
					auto Poi = Pois.at(i);

					if (!Poi)
						continue;

					auto Loc = Poi->GetActorLocation();
					std::string TagStr = "?";

					static auto LocationTagOffset = Poi->GetOffset("LocationTag", false);

					if (LocationTagOffset != -1)
						TagStr = Poi->Get<FName>(LocationTagOffset).ToString();

					LOG_INFO(LogBots, "POI[{}] {} tag={} X={} Y={} Z={}", i, Poi->GetName(), TagStr, Loc.X, Loc.Y, Loc.Z);
				}

				Pois.Free();
			}
		}

		// 1. Spawn the bots (a few per tick, once a human is connected, only during warmup)

		if (bBotsModeEnabled && BotsToSpawnRemaining > 0 && Phase == EAthenaGamePhase::Warmup && PlayerBot::IsReadyToSpawnBot() && Now >= NextSpawnBatchTime)
		{
			auto NetDriver = World->GetNetDriver();

			if (NetDriver && NetDriver->GetClientConnections().Num() > 0)
			{
				const int Batch = (std::min)(BotsToSpawnRemaining, 3);
				const int Spawned = SpawnBotsAtPlayerStarts(Batch);

				BotsToSpawnRemaining -= Spawned;
				NextSpawnBatchTime = Now + 0.25f;

				if (Spawned == 0 && ++BotSpawnFailures > 20)
				{
					LOG_ERROR(LogBots, "Giving up spawning bots after too many failures!");
					BotsToSpawnRemaining = 0;
				}

				if (BotsToSpawnRemaining == 0)
					LOG_INFO(LogBots, "Finished spawning all bots! Total: {}", AllPlayerBotsToTick.size());
			}
		}

		// 2. Tick the bots

		if (Phase >= EAthenaGamePhase::Aircraft && AircraftStartTime < 0.f)
			AircraftStartTime = Now;

		static auto ServerThankBusDriverFn = FindObject<UFunction>(L"/Script/FortniteGame.FortPlayerControllerAthena.ServerThankBusDriver");
		static auto ServerAttemptAircraftJumpFn = FindObject<UFunction>(L"/Script/FortniteGame.FortPlayerControllerAthena.ServerAttemptAircraftJump");
		static auto JumpFn = FindObject<UFunction>(L"/Script/Engine.Character.Jump");

		AActor* Aircraft = Phase >= EAthenaGamePhase::Aircraft ? GetAircraft(GameState) : nullptr;

		for (auto& PlayerBot : AllPlayerBotsToTick)
		{
			auto CurrentPlayer = PlayerBot.Controller;

			if (!CurrentPlayer || CurrentPlayer->IsActorBeingDestroyed())
				continue;

			auto CurrentPlayerState = Cast<AFortPlayerStateAthena>(CurrentPlayer->GetPlayerState());

			if (!CurrentPlayerState)
				continue;

			// NOTE: after jumping from the bus the controller gets a NEW pawn, so always ask the controller.
			auto CurrentPawn = CurrentPlayer->GetPawn();

			if (Phase >= EAthenaGamePhase::Aircraft && !PlayerBot.bJumped)
			{
				if (PlayerBot.ThankAtTime < 0.f)
				{
					PlayerBot.ThankAtTime = AircraftStartTime + 1.f + (std::rand() % 50) / 10.f; // 1 - 6s after the bus started
					PlayerBot.JumpAtTime = (std::rand() % 15) / 10.f; // how many seconds BEFORE the end of the route (0 - 1.4)
				}

				bool bInAircraft = CurrentPlayerState->IsInAircraft();

				// Fallback: if the game did not put the bot in the bus by itself, do it manually (once).
				if (!bInAircraft && !PlayerBot.bTriedEnterAircraft && Aircraft && Now > AircraftStartTime + 3.f)
				{
					PlayerBot.bTriedEnterAircraft = true;
					LOG_INFO(LogBots, "Bot {} was not in the aircraft, entering manually.", CurrentPlayerState->GetPlayerName().ToString());
					AFortPlayerControllerAthena::EnterAircraftHook(CurrentPlayer, Aircraft);
					bInAircraft = CurrentPlayerState->IsInAircraft();
				}

				if (!bInAircraft)
				{
					// The game itself can drop the bot from the bus: we still have to drive its fall.
					if (PlayerBot.bWasInAircraft && CurrentPawn)
					{
						PlayerBot.bJumped = true;
						LOG_INFO(LogBots, "[Landing] the game dropped a bot from the bus");
						BotStartLanding(PlayerBot, CurrentPawn, Now);
					}

					continue;
				}

				PlayerBot.bWasInAircraft = true;

				if (!PlayerBot.bThanked && Now >= PlayerBot.ThankAtTime)
				{
					PlayerBot.bThanked = true;

					if (ServerThankBusDriverFn)
						CurrentPlayer->ProcessEvent(ServerThankBusDriverFn);
				}

				// Stay in the bus until the end of the route, like an AFK player.
				const float DropEndTime = Aircraft ? GetBusDropEndTime(Aircraft) : -1.f;
				const bool bEndOfRoute = DropEndTime > 0.f
					? GameState->GetServerWorldTimeSeconds() >= DropEndTime - PlayerBot.JumpAtTime - 0.5f
					: (Phase > EAthenaGamePhase::Aircraft || Now >= AircraftStartTime + 45.f);

				if (bEndOfRoute && ServerAttemptAircraftJumpFn)
				{
					PlayerBot.bJumped = true;
					LOG_INFO(LogBots, "[Landing] jump: DropEndTime={} ServerTime={}", DropEndTime, GameState->GetServerWorldTimeSeconds());

					FRotator JumpRotation{};
					CurrentPlayer->ProcessEvent(ServerAttemptAircraftJumpFn, &JumpRotation);

					if (auto NewPawn = CurrentPlayer->GetPawn())
						BotStartLanding(PlayerBot, NewPawn, Now);
				}

				continue;
			}

			if (!CurrentPawn || CurrentPawn->IsActorBeingDestroyed())
			{
				if (PlayerBot.bInAir)
				{
					PlayerBot.bInAir = false;
					LOG_INFO(LogBots, "[Landing] LOST PAWN t={} exists={}", Now - PlayerBot.AirStartTime, CurrentPawn != nullptr);
				}

				continue;
			}

			if (PlayerBot.bInAir)
			{
				BotTickLanding(PlayerBot, CurrentPawn, Now, Dt);
				continue;
			}

			// 3. Very simple "casual player" movement: wander around in random directions, sometimes stand still, sometimes jump.

			if (Phase == EAthenaGamePhase::Warmup && !PlayerBot.bMovementWoken)
			{
				PlayerBot.bMovementWoken = true;
				BotWakeMovement(CurrentPawn);
			}

			if (Now >= PlayerBot.NextDecisionTime)
			{
				auto Loc = CurrentPawn->GetActorLocation();

				// moved less than 100 units while it should have been walking -> movement component is not simulating
				if (PlayerBot.bMoving && PlayerBot.bHasBaseline && !PlayerBot.bUseTeleport)
				{
					const float dx = Loc.X - PlayerBot.LastX;
					const float dy = Loc.Y - PlayerBot.LastY;

					if (dx * dx + dy * dy < 100.f * 100.f)
					{
						PlayerBot.bUseTeleport = true;
						LOG_INFO(LogBots, "Bot {} is not moving, switching to teleport movement.", CurrentPlayerState->GetPlayerName().ToString());
					}
				}

				PlayerBot.LastX = Loc.X;
				PlayerBot.LastY = Loc.Y;
				PlayerBot.bHasBaseline = true;

				PlayerBot.NextDecisionTime = Now + 2.f + (std::rand() % 60) / 10.f;
				PlayerBot.bMoving = (std::rand() % 100) < 80;
				PlayerBot.MoveYaw = (float)(std::rand() % 360);

				if (PlayerBot.bMoving)
					BotLook(CurrentPlayer, PlayerBot.MoveYaw);

				if (JumpFn && (std::rand() % 100) < 25)
					CurrentPawn->ProcessEvent(JumpFn);
			}

			if (PlayerBot.bMoving)
			{
				if (PlayerBot.bUseTeleport)
					BotTeleportStep(CurrentPawn, PlayerBot.MoveYaw, 350.f * Dt);
				else
					BotWalk(CurrentPlayer, CurrentPawn, PlayerBot.MoveYaw);
			}
		}
	}
}

namespace Bosses
{

}
