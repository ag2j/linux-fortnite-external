# Offsets — Fortnite 44.00 (CL-61084164)

Verified 2026-12-06 against the live game process
(`FortniteClient-Win64-Shipping.exe`, image base `0x140000000`) with the
overlay's `--selftest` mode. The core chain was additionally cross-checked
against the public 44.00 dump posted on UnknownCheats.

## Globals

| Name | Offset / RVA | Notes |
|---|---:|---|
| `GNames` (FNamePool) | `0x1C4786C0` | 44.00 encrypted pool |
| `FNamePool::Blocks` | `+0x6768` | block array inside the pool |
| `GEngine` | `0x1C5CBD78` | global slot holding `UEngine*` |
| `GWorld` (encrypted fallback) | `0x1C5CA2F0` | `world = 0xB52B23A9 - read64(slot)` |
| `UEngine::GameViewport` | `0xB70` | |
| `UGameViewportClient::World` | `0x78` | |

World resolution used by `fncheat`:

```
GEngine -> +0xB70 GameViewport -> +0x78 World
```

The encrypted `GWorld` slot is kept as a fallback.

## UObject / UStruct

| Name | Offset |
|---|---:|
| `UObject::ClassPrivate` | `0x08` |
| `UObject::NamePrivate` | `0x18` |
| `UStruct::SuperStruct` | `0x40` |

AActor's class pointer is at `+0x08` in 44.00. Class identity is resolved
through the encrypted FName pool (`Object + 0x18`), walking `SuperStruct` until
`PlayerPawn` / `BuildingContainer` is found. No static class RVAs are required,
so a class-layout move cannot break ESP.

## World / level / player

| Name | Offset |
|---|---:|
| `UWorld::PersistentLevel` | `0x40` |
| `UWorld::Levels` | `0x1F8` |
| `UWorld::OwningGameInstance` | `0x258` |
| `ULevel::Actors` | `0x130` |
| `UGameInstance::LocalPlayers` | `0x38` |
| `UPlayer::PlayerController` | `0x30` |
| `APlayerController::PlayerState` | `0x280` |
| `APlayerController::AcknowledgedPawn` | `0x320` |
| `APlayerController::PlayerCameraManager` | `0x330` |
| `APawn::PlayerState` | `0x298` |
| `APlayerState::PawnPrivate` | `0x2F0` |
| `AFortPlayerStateAthena::TeamIndex` | `0x1001` |
| `bIsABot` | `0x282` |
| `bIsCrouched` | `0x440` |
| `KillScore` | `0x1018` |
| `Platform` | `0x408` |
| `HabaneroComponent` | `0x9A0` |
| `PlayerName` (FString) | `0xA70` |
| `PlayerNamePrivate` fallback (FString) | `0x310` |

### Platform / bot

| Name | Class | Offset |
|---|---|---:|
| `Platform` (FString, `"WIN"`/`"PS5"`/`"XSX"`/`"SWT"`) | `AFortPlayerState` | `0x408` |
| `TrustedPlatformType` (u8 enum, consoles only) | `AFortPlayerState` | `0x9AC` |
| `PlayerOSSName` (encrypted `FName`) | `AFortPlayerState` | `0x9A8` |
| `AnalyticsPlatform` (FString, backup) | `AFortPlayerState` | `0x9B0` |
| `PlayerRole` (u8, `0` Player .. `3` Inactive) | `AFortPlayerState` | `0x394` |
| `bIsABot` (bit `0x08`), `bIsSpectator` (bit `0x02`) | `APlayerState` | `0x282` |
| `UniqueID` (`FUniqueNetIdRepl`, 0x30) | `APlayerState` | `0x288` |
| `StartTime` (i32) | `APlayerState` | `0x284` |
| `bIsAModerationBot` (bit `0x01`) | `AFortPlayerStateAthena` | `0x16E6` |
| `bIsAnAthenaGameParticipant` (bit `0x01`) | `AFortPlayerStateAthena` | `0x16E7` |
| `BotUniqueId` (`FUniqueNetIdRepl`, 0x30) | `AFortPlayerStateAthena` | `0x1710` |

`TrustedPlatformType`: `0 Unknown, 1 Untrusted, 2 PS4, 3 PS5, 4 XboxOne,
5 Nintendo`. There is no PC value — PC is identified from the `Platform`
string / `PlayerOSSName` only.

### Spectators

| Name | Class | Offset |
|---|---|---:|
| `SpectatorArray` (`TArray<AFortPlayerState*>`) | `AFortGameStateAthena` | `0x1890` |
| `PartyMemberSpectatorArray` (`TArray<AFortPlayerState*>`) | `AFortGameStateAthena` | `0x18A0` |
| `SpectatorPawn` | `APlayerController` | `0x660` |

Reached through the already-resolved `UWorld::GameState`. The list is filtered
with `bIsABot` and `PlayerRole` (replay spectators / inactive are dropped).

There is **no** `SpectateStartTime` in this build, so the `[42s]` counter in the
overlay is stamped locally the first time a spectator's `UniqueID` shows up and
is reset when that id disappears from the array.

`APawn::bIsDying (0x738)` / `bIsDBNO (0x8A8)` are read to keep corpses
(`bIsDying`) out of the aim target list while still drawing downed players.

## Game state / visibility clock

| Name | Offset |
|---|---:|
| `UWorld::GameState` | `0x1E0` |
| `UWorld::Seconds` | `0x1A0` (double) |
| `AGameStateBase::ServerWorldTimeSecondsDelta` | `0x2B0` |
| `AGameStateBase::PlayerArray` | `0x290` |
| `USkinnedMeshComponent::LastRenderTime` | `0x330` (float) |

Visibility check: a mesh is rendered when
`UWorld::Seconds - mesh+0x330 <= 0.06`. This is what the overlay's
"Visible only" aim option uses; behind-cover enemies stop being acquired.

## Weapons / projectiles

| Name | Offset |
|---|---:|
| `APawn::CurrentWeapon` | `0x9F8` |
| `AFortWeapon::WeaponData` | `0x698` |
| `UItemDefinitionBase::ItemName` | `0x38` |
| `AFortWeapon::AmmoCount` | `0x1230` |
| `AFortWeapon::bIsReloadingWeapon` | `0x3B9` |
| `AFortWeapon::LastFireTime` | `0x1124` |
| `AFortWeapon::LastFireTimeVerified` | `0x112C` |
| `AFortPawn::LastDamagedTime` | `0xE70` |
| `ProjectileSpeed` | `0x2428` |
| `ProjectileGravity` | `0x242C` |
| `USceneComponent::ComponentVelocity` | `0x180` |

## Aim helper state (AFortPlayerController)

| Name | Offset |
|---|---:|
| `PlayerController::NetConnection` | `0x4B0` |
| `PlayerController::RotationInput` | `0x4B8` |
| `TargetedFortPawn` | `0x17B8` |
| `LocationUnderReticle` | `0x2280` |
| `PlayerAimOffset` | `0x2410` |
| `WeaponRecoilOffset` | `0x2428` |
| `WeaponOffsetCorrection` | `0x2440` |

The aim path does not touch these; they are listed for reversal work.

## Camera

| Name | Offset |
|---|---:|
| `UWorld::CachedViewLocation` | `0x180` |
| `UWorld::CachedViewMatrix` | `0x190` |
| `APlayerCameraManager::CameraCache` | `0x15A0` |
| `POV::Location` | `0x15B0` (3 doubles) |
| `POV::Rotation` | `0x15C8` (3 doubles) |
| `POV::FOV` | `0x15E0` (float) |
| `APlayerCameraManager::DefaultFOV` | `0x28C` |
| `APlayerController::FovMultiplier` | `0x37C` |

The matrix pointer at `UWorld+0x190` stores the orthonormal basis in columns
(`right`, `up`, `forward`) and the projection matrix at `+0x80`
(`m00 = 1 / tan(hfov/2)`). The previous `0x170/0x180` pair is still probed as a
fallback.

## Actor / mesh / bones

| Name | Offset |
|---|---:|
| `AActor::RootComponent` | `0x1B0` |
| `ACharacter::Mesh` | `0x2F8` |
| `USceneComponent::ComponentToWorld` | `0x1E0` |
| `USkinnedMesh::BoneArray` | `0x660` |
| `USkinnedMesh::ComponentSpaceTransforms` | `0x670` |
| `USkinnedMesh::LastRenderTime` | `0x330` (float) |
| bone stride | `0x60` (FTransform, translation at `+0x20`) |

## ABuildingContainer (chest / ammo box)

| Name | Offset |
|---|---:|
| `HighestRarity` | `0xD30` |
| `SearchedFlags` (`bAlreadySearched` bit 4) | `0xD32` |
| `SpawnSourceOverride` | `0xBC8` |
| `SearchText` | `0xD90` |
| `ChosenRandomUpgrade` | `0xC14` |

The container block moved `+8` from 43.11 (`SearchedFlags` `0xD2A` →
`0xD32`), so `HighestRarity` is read at `0xD30` and range-checked against the
`EFortRarity` enum (0–8); an out-of-range byte is treated as Common. The
searched bit is bit 4 of `0xD32`, matching the 44.00 dump.

## AFortPickup (floor loot)

| Name | Offset |
|---|---:|
| `PrimaryPickupItemEntry` | `0x370` |
| `FItemEntry::ItemDefinition` | `0x10` |
| `FItemEntry::ItemDataList` | `0x28` |
| `UFortItemDefinition::DataList` | `0x68` |
| `UItemDefinitionBase::ItemName` | `0x38` |
| `UFortWeaponItemDefinition::DisplayTier` | `0x296` |
| `bPickedUp` | `0x294` |
| `bClientUseInterpolationOnly` | `0x295` |
| `PickupLocationData` | `0x418` |

Pickup reads are not enabled in the overlay yet (container ESP only); the
constants are kept in `src/fncheat.cpp` for match-time validation.

## `EFortRarity` (44.00)

```
0 Common, 1 Uncommon, 2 Rare, 3 Epic, 4 Legendary,
5 Mythic, 6 Transcendent, 7 Immortal, 8 Unattainable
```

The overlay clamps any rarity byte above 8 to Common before bucketing colours.
