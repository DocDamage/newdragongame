#include "ScalebornRiderActionComponent.h"

#include "Animation/AnimSequence.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/Paths.h"
#include "ScalebornRiderAnimationComponent.h"

namespace ScalebornRiderRoutes
{
	const TCHAR* const Directions[] = {
		TEXT("Forward"), TEXT("ForwardRight"), TEXT("Right"), TEXT("BackRight"),
		TEXT("Back"), TEXT("BackLeft"), TEXT("Left"), TEXT("ForwardLeft")
	};

	FName Role(const TCHAR* Gear, const TCHAR* Action, const TCHAR* Direction = TEXT(""))
	{
		return FName(FString::Printf(TEXT("%s %s %s"), Gear, Action, Direction).TrimEnd());
	}

	const TCHAR* Direction(const FString& Name)
	{
		const FString Key = Name.ToLower().Replace(TEXT("-loop"), TEXT(""));
		const bool bLeft = Key.Contains(TEXT("left")) || Key.EndsWith(TEXT("_l"));
		const bool bRight = Key.Contains(TEXT("right")) || Key.EndsWith(TEXT("_r"));
		const bool bBack = Key.Contains(TEXT("back")) || Key.Contains(TEXT("bwd")) || Key.EndsWith(TEXT("_b"));
		const bool bForward = Key.Contains(TEXT("forward")) || Key.Contains(TEXT("fwd")) || Key.EndsWith(TEXT("_f"));
		if (Key.EndsWith(TEXT("lb")) || (bLeft && bBack)) return Directions[5];
		if (Key.EndsWith(TEXT("rb")) || (bRight && bBack)) return Directions[3];
		if (Key.EndsWith(TEXT("lf")) || (bLeft && bForward)) return Directions[7];
		if (Key.EndsWith(TEXT("rf")) || (bRight && bForward)) return Directions[1];
		if (bLeft || Key.EndsWith(TEXT("dodgel"))) return Directions[6];
		if (bRight || Key.EndsWith(TEXT("dodger"))) return Directions[2];
		if (bBack || Key.EndsWith(TEXT("runb")) || Key.EndsWith(TEXT("walkb")) || Key.EndsWith(TEXT("dodgeb"))) return Directions[4];
		return Directions[0];
	}

	const TCHAR* const SpearGrips[] = {
		TEXT("1H01"), TEXT("1H02"), TEXT("1H03"), TEXT("1H04"),
		TEXT("2H01"), TEXT("2H02"), TEXT("2H03"), TEXT("2H04"), TEXT("2H05"), TEXT("2H06")
	};
	constexpr int32 FirstTwoHandedGrip = 4;

	FString SpearFolder(int32 Grip)
	{
		return FString::Printf(TEXT("%sHand/Pose%s"), Grip < FirstTwoHandedGrip ? TEXT("1") : TEXT("2"), SpearGrips[Grip] + 2);
	}

	bool ParseSpearTransfer(const FString& Id, FString& From, FString& To)
	{
		if (!Id.StartsWith(TEXT("Weapons/Spear/")) && !Id.StartsWith(TEXT("Weapons/SpearProp/"))) return false;
		FString Name = FPaths::GetCleanFilename(Id);
		Name.RemoveFromStart(TEXT("A_"));
		Name.RemoveFromStart(TEXT("SpearIK_"));
		if (!Name.Split(TEXT("_to_"), &From, &To)) return false;
		return To.Len() == 4 && From.Len() == 4;
	}

	FName SpearTransferRole(const FString& From)
	{
		return FName(FString(TEXT("Spear grip from ")) + From);
	}

	struct FClipRoute
	{
		const TCHAR* Clip;
		const TCHAR* Role;
		const TCHAR* Hint;
	};

	const FClipRoute Routes[] = {
		{TEXT("Mixamo/Unarmed_Combat/Standing_Idle_To_Fight_Idle"), TEXT("Unarmed guard start"), TEXT("Hold right mouse while unarmed")},
		{TEXT("Mixamo/Unarmed_Combat/Fight_Idle_To_Standing_Idle"), TEXT("Unarmed guard exit"), TEXT("Release right mouse while in guard")},
		{TEXT("Mixamo/Hit_Reactions/Rib_Hit"), TEXT("Unarmed hit Left"), TEXT("Take a light hit from Scarlett's left")},
		{TEXT("Mixamo/Field_Work/Plant_Tree"), TEXT("Crop plant"), TEXT("Plant at a homestead plot with E")},
		{TEXT("Mixamo/Field_Work/Pull_Plant"), TEXT("Crop harvest"), TEXT("Harvest a mature plot with E")},
		{TEXT("Mixamo/Ground_Recovery/Recover_From_Back"), TEXT("Knockdown recovery"), TEXT("Stand up after a knockdown")},
		{TEXT("Mixamo/Ground_Recovery/Kip_Up"), TEXT("Quick knockdown recovery"), TEXT("Press Q once Scarlett is down")},
		{TEXT("Mixamo/Field_Combat/Fireball"), TEXT("Ground spell release"), TEXT("Release the ground spell with G")},
		{TEXT("Mixamo/Field_Combat/Block"), TEXT("Unarmed guard start"), TEXT("Hold right mouse while unarmed")},
		{TEXT("Mixamo/Field_Combat/Block_Hold"), TEXT("Unarmed guard loop"), TEXT("Hold right mouse while unarmed")},
		{TEXT("Mixamo/Field_Combat/Rifle_Draw"), TEXT("Rifle Equip"), TEXT("Draw the rifle with Period")},
		{TEXT("Mixamo/Field_Combat/Rifle_Stow"), TEXT("Rifle stow"), TEXT("Stow the drawn rifle with Period")},
		{TEXT("Mixamo/Field_Combat/Unarmed_Equip_Over_Shoulder"), TEXT("Greatsword draw"), TEXT("Equip a greatsword")},
		{TEXT("Mixamo/Hit_Reactions/Punch_Impact"), TEXT("Unarmed hit Forward"), TEXT("Take a frontal hit")},
		{TEXT("Mixamo/Hit_Reactions/Getting_Up"), TEXT("Knockdown recovery"), TEXT("Stand up after a knockdown")},
		{TEXT("Mixamo/Hit_Reactions/Stand_Up"), TEXT("Knockdown recovery"), TEXT("Stand up after a knockdown")},
		{TEXT("Mixamo/Field_Work/Pick_Fruit"), TEXT("Crop harvest"), TEXT("Harvest a mature crop with E")},
		{TEXT("Mixamo/Field_Work/Pick_Fruit_1"), TEXT("Crop harvest"), TEXT("Harvest a mature crop with E")},
		{TEXT("Mixamo/Field_Work/Crate_Lift"), TEXT("Crate pickup"), TEXT("Lift a crate with E")},
		{TEXT("Mixamo/Field_Work/Lifting_Object"), TEXT("Crate pickup"), TEXT("Lift a crate with E")},
		{TEXT("Mixamo/Field_Work/Ground_Pickup"), TEXT("Crate pickup"), TEXT("Lift a crate with E")},
		{TEXT("Mixamo/Field_Work/Picking_Up"), TEXT("Crate pickup"), TEXT("Lift a crate with E")},
		{TEXT("Mixamo/Field_Work/Reaching_Down"), TEXT("Crate pickup"), TEXT("Lift a crate with E")},
		{TEXT("Mixamo/Field_Work/Tender_Placement"), TEXT("Crate placement"), TEXT("Set a carried crate down with E")},
		{TEXT("Mixamo/Cover/Cover_To_Stand"), TEXT("Leave cover"), TEXT("Press E in cover")},
		{TEXT("Mixamo/Cover/Cover_To_Stand_1"), TEXT("Leave cover"), TEXT("Press E in cover")},
		{TEXT("Mixamo/Cover/Left_Cover_Sneak"), TEXT("Cover slide left")},
		{TEXT("Mixamo/Cover/Left_Cover_Sneak_1"), TEXT("Cover slide left"), TEXT("Hold A in cover")},
		{TEXT("Mixamo/Cover/Right_Cover_Sneak"), TEXT("Cover slide right"), TEXT("Hold D in cover")},
		{TEXT("Mixamo/Paired_Actions/Double_Leg_Takedown_Attacker"), TEXT("Unarmed takedown")},
		{TEXT("Mixamo/Paired_Actions/Double_Leg_Takedown_Attacker_1"), TEXT("Unarmed takedown"), TEXT("Use E in front of an enemy sentry while unarmed")},
		{TEXT("Mixamo/Field_Movement/Jump_Over"), TEXT("Vault"), TEXT("Vault a low obstacle with Z")},
		{TEXT("Mixamo/Field_Movement/Jumping_Over_Into_Combat"), TEXT("Vault"), TEXT("Vault with a drawn blade using Z")},
		{TEXT("Mixamo/Field_Movement/Vault_Over_Box"), TEXT("Vault"), TEXT("Vault an obstacle with Z")},
		{TEXT("Fab/Traversal/Vault"), TEXT("Vault")},
		{TEXT("Traversal/LedgeReachBraced"), TEXT("Ledge grab"), TEXT("Grab a ledge from the air with Z")},
		{TEXT("Traversal/LedgeClimbBraced"), TEXT("Ledge climb"), TEXT("Climb from a hanging ledge with Space")},
		{TEXT("Mixamo/Farming/Cow_Milking"), TEXT("Milk cow"), TEXT("Milk a cow with E")},
		{TEXT("Mixamo/Farming/Wheelbarrow_Walk"), TEXT("Wheelbarrow walk"), TEXT("Push a wheelbarrow")},
		{TEXT("Mixamo/Farming/Wheelbarrow_Walk_2"), TEXT("Wheelbarrow walk")},
		{TEXT("Mixamo/Farming/Wheelbarrow_Walk_Turn"), TEXT("Wheelbarrow left"), TEXT("Turn left while pushing a wheelbarrow")},
		{TEXT("Mixamo/Farming/Wheelbarrow_Walk_Turn_2"), TEXT("Wheelbarrow right"), TEXT("Turn right while pushing a wheelbarrow")},
		{TEXT("Mixamo/Farming/Wheelbarrow_Idle"), TEXT("Wheelbarrow idle"), TEXT("Hold a parked wheelbarrow")},
		{TEXT("Mixamo/Farming/Wheelbarrow_Dump"), TEXT("Wheelbarrow dump"), TEXT("Dump wheelbarrow cargo with left mouse")},
		{TEXT("Mixamo/Actions/Throw_Object"), TEXT("Crate throw"), TEXT("Throw a carried crate with left mouse")},
		{TEXT("Mixamo/Farming/Holding_Idle"), TEXT("Crate idle"), TEXT("Stand while carrying a crate")},
		{TEXT("Mixamo/Farming/Box_Idle"), TEXT("Crate idle")},
		{TEXT("Mixamo/Farming/Holding_Walk"), TEXT("Crate walk"), TEXT("Walk while carrying a crate")},
		{TEXT("Mixamo/Farming/Box_Walk_Arc"), TEXT("Crate walk")},
		{TEXT("Mixamo/Torch/Unarmed_Equip_Torch_01"), TEXT("Torch equip"), TEXT("Equip the torch with L")},
		{TEXT("Mixamo/Torch/Standing_Torch_Inspect_Downward"), TEXT("Torch inspect down"), TEXT("Look down and inspect with right mouse")},
		{TEXT("Mixamo/Torch/Standing_Torch_Inspect_Forward"), TEXT("Torch inspect forward"), TEXT("Inspect ahead with right mouse")},
		{TEXT("Mixamo/Torch/Standing_Torch_Inspect_Upward"), TEXT("Torch inspect up"), TEXT("Look up and inspect with right mouse")},
		{TEXT("Fab/Interaction/OpenDoor"), TEXT("Door use"), TEXT("Open or close a nearby door with E")},
		{TEXT("Fab/Interaction/ReachLever"), TEXT("Lever reach"), TEXT("Reach for a nearby lever with E")},
		{TEXT("Fab/Interaction/PullLever"), TEXT("Lever pull"), TEXT("Pull the lever to operate its linked door")},
		{TEXT("Fab/Interaction/ReleaseLever"), TEXT("Lever release"), TEXT("Let go after pulling a lever")},
		{TEXT("Mixamo/Farming/Dig_And_Plant_Seeds"), TEXT("Crop plant"), TEXT("Plant seeds in an empty plot with E")},
		{TEXT("Mixamo/Farming/Plant_A_Plant"), TEXT("Crop plant")},
		{TEXT("Mixamo/Farming/Watering"), TEXT("Crop water"), TEXT("Water a planted plot with E")},
		{TEXT("Mixamo/Farming/Pull_Plant"), TEXT("Crop harvest"), TEXT("Harvest a mature plot with E")},
		{TEXT("Mixamo/Farming/Pull_Plant_2"), TEXT("Crop harvest")},
		{TEXT("Combat/DualSword/Anim_EquipWeapon"), TEXT("Dual blade draw"), TEXT("Draw both blades with R")},
		{TEXT("Combat/DualSword/Anim_Equip"), TEXT("Dual blade draw")},
		{TEXT("Fab/MotifectCombat/DualDraw"), TEXT("Dual blade combo draw"), TEXT("Draw both blades during a combo")},
		{TEXT("Fab/MotifectCombat/DualDrawSlash"), TEXT("Dual blade combo draw")},
		{TEXT("Fab/MotifectCombat/SingleStow"), TEXT("Single blade stow"), TEXT("Sheathe a single blade with R")},
		{TEXT("Mixamo/Actions/Sheathing_Sword"), TEXT("Single blade stow")},
		{TEXT("Fab/Paragon/GroundCastFire"), TEXT("Ground spell release"), TEXT("Release the ground spell with G")},
		{TEXT("Fab/Paragon/HoverLand"), TEXT("Hover impact"), TEXT("Release the hover spell with H")},
		{TEXT("Traversal/LedgeReach"), TEXT("Ledge grab"), TEXT("Reach for a ledge with Z")},
		{TEXT("Mixamo/Climbing/Jump_To_Hang"), TEXT("Ledge grab")},
		{TEXT("Mixamo/Climbing/Jump_To_Freehang"), TEXT("Ledge grab")},
		{TEXT("Mixamo/Climbing/Stand_To_Freehang"), TEXT("Ledge grab")},
		{TEXT("Mixamo/Climbing/Drop_To_Freehang"), TEXT("Ledge grab")},
		{TEXT("Traversal/LedgeHold"), TEXT("Ledge hold"), TEXT("Hang from a ledge")},
		{TEXT("Fab/Traversal/LedgeHang"), TEXT("Ledge hold")},
		{TEXT("Mixamo/Climbing/Hanging_Idle"), TEXT("Ledge hold")},
		{TEXT("Traversal/LedgeClimb"), TEXT("Ledge climb"), TEXT("Climb from a ledge with W or Space")},
		{TEXT("Fab/Traversal/LedgePullUp"), TEXT("Ledge climb")},
		{TEXT("Mixamo/Climbing/Freehang_Climb"), TEXT("Ledge climb")},
		{TEXT("Traversal/LedgeDrop"), TEXT("Ledge drop"), TEXT("Let go of a ledge with S or Q")},
		{TEXT("Mixamo/Climbing/Freehang_Drop"), TEXT("Ledge drop")},
		{TEXT("Traversal/ShimmyLeft"), TEXT("Ledge shimmy left"), TEXT("Shimmy left with A")},
		{TEXT("Mixamo/Climbing/Left_Shimmy"), TEXT("Ledge shimmy left")},
		{TEXT("Mixamo/Climbing/Free_Hang_Hop_Left"), TEXT("Ledge hop left"), TEXT("Hop left while hanging with A + Space")},
		{TEXT("Traversal/ShimmyRight"), TEXT("Ledge shimmy right"), TEXT("Shimmy right with D")},
		{TEXT("Mixamo/Climbing/Right_Shimmy"), TEXT("Ledge shimmy right")},
		{TEXT("Mixamo/Climbing/Free_Hang_Hop_Right"), TEXT("Ledge hop right"), TEXT("Hop right while hanging with D + Space")},
		{TEXT("Traversal/RopeReach"), TEXT("Rope grab"), TEXT("Grab the rope with Z")},
		{TEXT("Mixamo/Swinging/Start_Swinging"), TEXT("Rope grab")},
		{TEXT("Mixamo/Swinging/Run_And_Swing"), TEXT("Rope grab")},
		{TEXT("Traversal/RopeHang"), TEXT("Rope swing"), TEXT("Swing while hanging from the rope")},
		{TEXT("Mixamo/Swinging/Swinging"), TEXT("Rope swing")},
		{TEXT("Mixamo/Swinging/Swinging_1"), TEXT("Rope swing")},
		{TEXT("Traversal/RopeJump"), TEXT("Rope release"), TEXT("Jump off the rope with Space")},
		{TEXT("Mixamo/Swinging/Swing_To_Land"), TEXT("Rope release")},
		{TEXT("Mixamo/Swinging/Swing_To_Land_1"), TEXT("Rope release")},
		{TEXT("Mixamo/Swinging/Swing_To_Land_2"), TEXT("Rope release")},
		{TEXT("Mixamo/Swinging/Swing_To_Land_3"), TEXT("Rope release")},
		{TEXT("Mixamo/Swinging/Swing_Into_Wall"), TEXT("Rope collision"), TEXT("React when the rope swings into a wall")},
		{TEXT("Mixamo/Swinging/Wall_Crash"), TEXT("Rope collision")},
		{TEXT("Riding/Rider_Idle_Animations/AS_Relaxed_Sitting"), TEXT("Saddle idle"), TEXT("Sit still in the saddle")},
		{TEXT("Riding/Rider_Idle_Animations/AS_One-Handed_Relaxed_Idle"), TEXT("Saddle idle")},
		{TEXT("Riding/Rider_Idle_Animations/AS_Looking_Around"), TEXT("Saddle look"), TEXT("Look around during a steady hover")},
		{TEXT("Riding/Rider_Idle_Animations/AS_Excited_Idle"), TEXT("Saddle look")},
		{TEXT("Riding/Rider_Idle_Animations/AS_Nervous_Idle"), TEXT("Saddle look")},
		{TEXT("Riding/Rider_Idle_Animations/AS_Nervous_Idle_2"), TEXT("Saddle look")},
		{TEXT("Riding/Rider_Idle_Animations/AS_Hands-free_balance"), TEXT("Saddle balance start"), TEXT("Let go of the saddle during a steady hover")},
		{TEXT("Riding/Rider_Idle_Animations/AS_Hands-free_balance_Loop"), TEXT("Saddle balance"), TEXT("Balance during a steady hover")},
		{TEXT("Riding/Rider_Idle_Animations/AS_Sleeping_on_Dragon"), TEXT("Saddle rest start"), TEXT("Settle in while the dragon rests")},
		{TEXT("Riding/Rider_Idle_Animations/AS_Sleeping_on_Dragon_Loop"), TEXT("Saddle rest"), TEXT("Sleep while the dragon rests")},
		{TEXT("Riding/Bow_Arrow/Hit_React/AS_React_1"), TEXT("Saddle damage"), TEXT("React to damage in the saddle")},
		{TEXT("Riding/Bow_Arrow/Hit_React/AS_React_2"), TEXT("Saddle damage")},
		{TEXT("Fab/Recovery/FallLoop"), TEXT("Free fall"), TEXT("Fall during an unassisted descent")},
		{TEXT("Mannequin/Unarmed/Jump/MM_Fall_Loop"), TEXT("Free fall")},
		{TEXT("Mannequin/Unarmed/Jump/MM_Jump"), TEXT("Unarmed jump"), TEXT("Jump on foot with Space")},
		{TEXT("Mixamo/Magic_Locomotion/Standing_Jump"), TEXT("Unarmed jump")},
		{TEXT("Mixamo/Magic_Locomotion/Standing_Jump_Running"), TEXT("Unarmed running jump"), TEXT("Jump while running")},
		{TEXT("Combat/DualSword/Anim_Jump_Start"), TEXT("Dual blades jump"), TEXT("Jump with both blades drawn")},
		{TEXT("Combat/DualSword/Anim_Jump_Loop"), TEXT("Dual blades fall"), TEXT("Fall with both blades drawn")},
		{TEXT("Combat/DualSword/Anim_Jump_End"), TEXT("Dual blades land"), TEXT("Land with both blades drawn")},
		{TEXT("Mannequin/Unarmed/Jump/MM_Land"), TEXT("Unarmed land"), TEXT("Land on foot")},
		{TEXT("Mixamo/Magic_Locomotion/Standing_Land_To_Standing_Idle"), TEXT("Unarmed land")},
		{TEXT("Mixamo/Magic_Locomotion/Standing_Jump_Running_Landing"), TEXT("Unarmed running land"), TEXT("Land with forward momentum")},
		{TEXT("Mixamo/Pro_Longbow/Fall_A_Loop"), TEXT("Bow fall"), TEXT("Fall with a bow equipped")},
		{TEXT("Mixamo/Pro_Longbow/Fall_A_Land_To_Standing_Idle_01"), TEXT("Bow land"), TEXT("Land with a bow equipped")},
		{TEXT("Mixamo/Pro_Longbow/Fall_A_Land_To_Run_Forward"), TEXT("Bow running land"), TEXT("Land with a bow equipped and forward momentum")}
	};

	const FClipRoute* FindRoute(FName Clip)
	{
		static const TMap<FName, const FClipRoute*> ByClip = []
		{
			TMap<FName, const FClipRoute*> Index;
			for (const FClipRoute& Route : Routes) Index.Add(FName(Route.Clip), &Route);
			return Index;
		}();
		return ByClip.FindRef(Clip);
	}

	const TCHAR* Gear(const FString& Id)
	{
		if (Id.StartsWith(TEXT("Mannequin/Unarmed/")) || Id.StartsWith(TEXT("Mixamo/Magic_Locomotion/"))
			|| Id.StartsWith(TEXT("Mixamo/Pro_Magic_Locomotion/"))) return TEXT("Unarmed");
		if (Id.StartsWith(TEXT("Combat/DualSword/"))) return TEXT("Dual blades");
		if (Id.StartsWith(TEXT("Combat/Sword/")) || Id.StartsWith(TEXT("Combat/Saber/"))) return TEXT("Single blade");
		if (Id.StartsWith(TEXT("Combat/Warrax/"))) return TEXT("Axe");
		if (Id.StartsWith(TEXT("Weapons/Hammer/"))) return TEXT("Hammer");
		if (Id.StartsWith(TEXT("Weapons/Spear/"))) return TEXT("Spear");
		if (Id.StartsWith(TEXT("Mixamo/Pro_Longbow/"))) return TEXT("Bow");
		if (Id.StartsWith(TEXT("Mixamo/Torch/"))) return TEXT("Torch");
		if (Id.StartsWith(TEXT("Mannequin/Pistol/")) || Id.StartsWith(TEXT("Weapons/Pistol/"))) return TEXT("Pistol");
		if (Id.StartsWith(TEXT("Mannequin/Rifle/")) || Id.StartsWith(TEXT("Weapons/Rifle/"))) return TEXT("Rifle");
		if (Id.StartsWith(TEXT("Mixamo/Great_Sword/"))) return TEXT("Greatsword");
		if (Id.StartsWith(TEXT("Mixamo/Sword_And_Shield/"))) return TEXT("Sword and shield");
		return nullptr;
	}
}

FName UScalebornRiderActionComponent::GetContextualGameplayRole(FName Clip)
{
	using namespace ScalebornRiderRoutes;
	if (const FClipRoute* Route = FindRoute(Clip)) return FName(Route->Role);

	const FString Id = Clip.ToString();
	FString From, To;
	if (ParseSpearTransfer(Id, From, To)) return SpearTransferRole(From);

	if (Id.StartsWith(TEXT("Mannequin/Death/"))) return Role(TEXT("Death"), Direction(FPaths::GetCleanFilename(Id)));
	if (Id.StartsWith(TEXT("Riding/Bow_Arrow/Death/"))) return FName(TEXT("Mounted death"));
	const TCHAR* Equipment = Gear(Id);
	if (!Equipment) return NAME_None;

	const FString Name = FPaths::GetCleanFilename(Id);
	if (Id.StartsWith(TEXT("Weapons/Pistol/")) || Id.StartsWith(TEXT("Weapons/Rifle/")))
	{
		if (Name.Contains(TEXT("Pivot")) || Name.Contains(TEXT("Turn")) || Name.Contains(TEXT("IdleBreak"))
			|| Name.StartsWith(TEXT("JumpStart")) || Name.StartsWith(TEXT("Land")) || Name == TEXT("FallLoop"))
		{
			return Role(Equipment, *Name.Replace(TEXT("Alt"), TEXT("")));
		}
		if (Name.Contains(TEXT("Start")) || Name.Contains(TEXT("Stop")) || Name.StartsWith(TEXT("Sprint")))
		{
			return Role(Equipment, *Name.Replace(TEXT("Alt"), TEXT("")));
		}
		if (Name.StartsWith(TEXT("Walk"))) return Role(Equipment, TEXT("walk"), Direction(Name));
		if (Name.StartsWith(TEXT("Run"))) return Role(Equipment, TEXT("run"), Direction(Name));
		if (Name == TEXT("CrouchIdle")) return Role(Equipment, TEXT("crouch"));
		if (Name.StartsWith(TEXT("Crouch"))) return Role(Equipment, TEXT("sneak"), Direction(Name));
		if (Name == TEXT("Idle")) return Role(Equipment, TEXT("idle"));
	}
	if (Id.StartsWith(TEXT("Mannequin/Pistol/")) || Id.StartsWith(TEXT("Mannequin/Rifle/")))
	{
		if (Name.EndsWith(TEXT("_Fire"))) return Role(Equipment, TEXT("Fire"));
		if (Name.EndsWith(TEXT("_DryFire"))) return Role(Equipment, TEXT("DryFire"));
		if (Name.EndsWith(TEXT("_Reload"))) return Role(Equipment, TEXT("Reload"));
		if (Name.EndsWith(TEXT("_Equip"))) return Role(Equipment, TEXT("Equip"));
		if (Name.EndsWith(TEXT("_Jump_Start"))) return Role(Equipment, TEXT("jump"));
		if (Name.EndsWith(TEXT("_Jump_Fall_Loop"))) return Role(Equipment, TEXT("fall"));
		if (Name.EndsWith(TEXT("_Jump_Fall_Land"))) return Role(Equipment, TEXT("land"));
		if (Id.Contains(TEXT("/Aim/")) || Id.Contains(TEXT("/HitReact/")) || Name.Contains(TEXT("Idle_ADS"))) return NAME_None;
	}
	if (Name.Contains(TEXT("Death")))
	{
		return Role(Equipment, TEXT("death"), Id.StartsWith(TEXT("Mixamo/Pro_Magic_Locomotion/")) ? Direction(Name) : TEXT(""));
	}
	const bool bSwordLoadout = FCString::Stricmp(Equipment, TEXT("Greatsword")) == 0 || FCString::Stricmp(Equipment, TEXT("Sword and shield")) == 0;
	if (Id.StartsWith(TEXT("Mixamo/Pro_Magic_Locomotion/")))
	{
		if (Name.Contains(TEXT("Magic_Area_Attack"))) return FName(TEXT("Hover impact"));
		if (Name.Contains(TEXT("Magic_Attack")) || Name.Contains(TEXT("Cast_Spell"))) return FName(TEXT("Ground spell release"));
		if (Name.Contains(TEXT("React_Small_From_"))) return Role(Equipment, TEXT("hit"), Direction(Name));
	}
	if (Id.StartsWith(TEXT("Mixamo/Torch/")))
	{
		if (Name == TEXT("Standing_Torch_Jump")) return Role(Equipment, TEXT("jump"));
		if (Name == TEXT("Standing_Torch_Jump_Running")) return Role(Equipment, TEXT("running jump"));
		if (Name == TEXT("Standing_Torch_Jump_Running_To_Standing_Idle")) return Role(Equipment, TEXT("running land"));
	}
	if (bSwordLoadout)
	{
		if (Name.StartsWith(TEXT("Draw_A_Great_Sword"))) return FName(TEXT("Greatsword draw"));
		if (Name.StartsWith(TEXT("Sheath_Sword"))) return FName(TEXT("Sword and shield stow"));
		if (Name.Contains(TEXT("Jump_Attack"))) return Role(Equipment, TEXT("air attack"));
		if (Name.Contains(TEXT("High_Spin")) || Name.Contains(TEXT("Slide_Attack")))
			return Role(Equipment, TEXT("heavy attack"));
		if (Name.Contains(TEXT("Attack")) || Name.Contains(TEXT("Slash"))) return Role(Equipment, TEXT("attack"));
		if (Name.Contains(TEXT("Kick"))) return Role(Equipment, TEXT("kick"));
		if (Name.Contains(TEXT("Impact"))) return Role(Equipment, TEXT("hit"), Directions[0]);
		if (Name.Contains(TEXT("Crouch")) && !Name.Contains(TEXT("Block"))) return Role(Equipment, TEXT("crouch"));
	}
	if (Name.Contains(TEXT("Defence_Hit")) || Name.Contains(TEXT("Block_React"))) return Role(Equipment, TEXT("guard hit"), Direction(Name));
	if (bSwordLoadout || Id.StartsWith(TEXT("Combat/DualSword/")) || Id.StartsWith(TEXT("Weapons/Spear/")))
	{
		if (Name.Contains(TEXT("Defence_Loop")) || Name.Contains(TEXT("Block_Idle"))) return Role(Equipment, TEXT("guard loop"));
		if (Name == TEXT("Anim_Defence_01") || Name.Contains(TEXT("_Block_")) || Name.Contains(TEXT("Blocking"))
			|| Name.EndsWith(TEXT("_Block"))) return Role(Equipment, TEXT("guard start"));
	}
	if (Name.Contains(TEXT("Jump")) && !Name.Contains(TEXT("Attack")) && !Name.Contains(TEXT("Land"))
		&& (bSwordLoadout || Id.StartsWith(TEXT("Mixamo/Pro_Magic_Locomotion/"))))
		return Role(Equipment, Name.Contains(TEXT("Running")) ? TEXT("running jump") : TEXT("jump"));
	if (Name.Contains(TEXT("Jump_Running_Landing"))) return Role(Equipment, TEXT("running land"));
	if (Name.Contains(TEXT("Land_To_Standing_Idle"))) return Role(Equipment, TEXT("land"));
	bool bTransition = Name.Contains(TEXT("stop")) || Name.Contains(TEXT("_to_")) || Name.Contains(TEXT("start"));
	if (Name.Contains(TEXT("Aim_Walk_"))) return Role(Equipment, TEXT("aim walk"), Direction(Name));
	if (Name.Contains(TEXT("Dodge")) && !Name.Contains(TEXT("Roll_To"))) return Role(Equipment, TEXT("dodge"), Direction(Name));
	if (bTransition) return NAME_None;
	if (Name.Contains(TEXT("walk"))) return Role(Equipment, Name.Contains(TEXT("Crouch")) ? TEXT("sneak") : TEXT("walk"), Direction(Name));
	if ((Name.Contains(TEXT("run")) || Name.Contains(TEXT("jog"))) && !Name.Contains(TEXT("jump")))
		return Role(Equipment, TEXT("run"), Direction(Name));
	if (!Name.Contains(TEXT("Idle")) || Name.Contains(TEXT("unarmed_Idle")) || Name.Contains(TEXT("Crouch"))) return NAME_None;
	return Role(Equipment, TEXT("idle"));
}

FString UScalebornRiderActionComponent::GetContextualGameplayHint(FName Clip, FName GameplayRole)
{
	using namespace ScalebornRiderRoutes;
	if (const FClipRoute* Route = FindRoute(Clip))
	{
		for (const FClipRoute& Entry : Routes)
		{
			if (Entry.Hint && FCString::Stricmp(Entry.Role, Route->Role) == 0) return Entry.Hint;
		}
	}
	if (GameplayRole.ToString().StartsWith(TEXT("Spear grip from ")))
	{
		return GameplayRole.ToString() + TEXT("  |  Caps Lock changes grip");
	}
	return GameplayRole.ToString();
}

FName UScalebornRiderActionComponent::GetAssignedGameplayAnimation(FName GameplayRole, FName DefaultClip) const
{
	const FName* Clip = ContextualGameplayAnimations.Find(GameplayRole);
	return Clip ? *Clip : DefaultClip;
}

const TCHAR* UScalebornRiderActionComponent::GetGameplayEquipment() const
{
	switch (EquippedWeapon)
	{
	case EScalebornRiderWeapon::None:
		return BladeStyle == EScalebornBladeStyle::Dual ? TEXT("Dual blades") : HasDrawnBlades() ? TEXT("Single blade") : TEXT("Unarmed");
	case EScalebornRiderWeapon::Axe: return TEXT("Axe");
	case EScalebornRiderWeapon::Bow: return TEXT("Bow");
	case EScalebornRiderWeapon::Hammer: return TEXT("Hammer");
	case EScalebornRiderWeapon::Polearm: return IsStaffEquipped() ? TEXT("Staff") : TEXT("Spear");
	case EScalebornRiderWeapon::Knife: return TEXT("Knife");
	case EScalebornRiderWeapon::Torch: return TEXT("Torch");
	case EScalebornRiderWeapon::Pistol: return TEXT("Pistol");
	case EScalebornRiderWeapon::DualPistols: return TEXT("Twin handguns");
	case EScalebornRiderWeapon::DualDaggers: return TEXT("Twin daggers");
	case EScalebornRiderWeapon::ChainKnives: return TEXT("Chain knives");
	case EScalebornRiderWeapon::Shuriken: return TEXT("Shuriken");
	case EScalebornRiderWeapon::Rifle: return TEXT("Rifle");
	case EScalebornRiderWeapon::ShatteredOath: return TEXT("Single blade");
	case EScalebornRiderWeapon::GreatSword: return TEXT("Greatsword");
	case EScalebornRiderWeapon::SwordShield: return TEXT("Sword and shield");
	default: return TEXT("");
	}
}

bool UScalebornRiderActionComponent::TickGameplayLocomotion(const FVector& Input, float LookYaw, float DeltaTime)
{
	using namespace ScalebornRiderRoutes;
	const TCHAR* Equipment = GetGameplayEquipment();
	const bool bMoving = !Input.IsNearlyZero();
	const bool bRunning = bMoving && bSprintHeld && !bSneakHeld;
	const FString CurrentGear(Equipment);
	const bool bNewDirectionalSet = CurrentGear == TEXT("Axe") || CurrentGear == TEXT("Bow") || CurrentGear == TEXT("Single blade");
	FName Clip;
	if (bMoving)
	{
		const FVector DirectionInput = FRotator(0.f, LookYaw, 0.f).UnrotateVector(Input);
		const int32 Octant = (FMath::RoundToInt(FMath::RadiansToDegrees(FMath::Atan2(DirectionInput.Y, DirectionInput.X)) / 45.0) + 8) % 8;
		const TCHAR* Gait = bRunning ? TEXT("run") : TEXT("walk");
		const int32 Cardinal = ((Octant + 1) / 2 * 2) % 8;
		if (bSneakHeld)
		{
			Clip = GetAssignedGameplayAnimation(Role(Equipment, TEXT("sneak"), Directions[Cardinal]));
		}
		if (Clip.IsNone()) Clip = GetAssignedGameplayAnimation(Role(Equipment, Gait, Directions[Octant]));
		if (Clip.IsNone() && Cardinal != Octant)
		{
			Clip = GetAssignedGameplayAnimation(Role(Equipment, Gait, Directions[Cardinal]));
		}
		if (Clip.IsNone() && HasFirearm())
		{
			Clip = GetFirearmGait(Octant, true, bRunning, bSneakHeld);
		}
		if (Clip.IsNone() && bNewDirectionalSet && !bSneakHeld)
		{
			const TCHAR* const AxeDirections[] = {TEXT("F"), TEXT("RF"), TEXT("R"), TEXT("R"), TEXT("B"), TEXT("L"), TEXT("L"), TEXT("F")};
			const TCHAR* const BowDirections[] = {TEXT("Forward"), TEXT("Forward"), TEXT("Right"), TEXT("Back"), TEXT("Back"), TEXT("Back"), TEXT("Left"), TEXT("Forward")};
			const TCHAR* const BladeDirections[] = {TEXT("F"), TEXT("RF"), TEXT("RF"), TEXT("RB"), TEXT("B"), TEXT("LB"), TEXT("LF"), TEXT("LF")};
			const TCHAR* Label = bRunning ? TEXT("Run") : TEXT("Walk");
			if (EquippedWeapon == EScalebornRiderWeapon::Axe)
			{
				const int32 Index = !bRunning && Octant == 1 ? 0 : Octant;
				Clip = FName(FString::Printf(TEXT("Combat/Warrax/AS_Warrax_%s_%s"), Label, AxeDirections[Index]));
			}
			else if (EquippedWeapon == EScalebornRiderWeapon::Bow)
			{
				Clip = FName(FString::Printf(TEXT("Mixamo/Pro_Longbow/Standing_%s_%s"), Label, BowDirections[Octant]));
			}
			else
			{
				Clip = FName(FString::Printf(TEXT("Combat/Sword/Locomotion/%s%s"), Label, BladeDirections[Octant]));
			}
		}
		if (Clip.IsNone() && EquippedWeapon == EScalebornRiderWeapon::Torch)
		{
			Clip = FName(FString::Printf(TEXT("Mixamo/Torch/%s_Torch_%s_%s"), bSneakHeld ? TEXT("Crouch") : TEXT("Standing"),
				bRunning ? TEXT("Run") : TEXT("Walk"), Directions[Cardinal]));
		}
		if (Clip.IsNone() && UsesSwordLoadout())
		{
			const bool bGreat = EquippedWeapon == EScalebornRiderWeapon::GreatSword;
			const TCHAR* List[] = {TEXT("Walk"), TEXT("Run"), TEXT("Strafe"), TEXT("Strafe_2"), TEXT("Walk_2")};
			const int32 Which = Octant == 2 || Octant == 3 ? 2 : Octant == 5 || Octant == 6 ? 3 : Octant == 4 ? 4 : bRunning ? 1 : 0;
			const TCHAR* Prefix = bGreat ? TEXT("Great_Sword") : TEXT("Sword_And_Shield");
			Clip = FName(FString::Printf(TEXT("Mixamo/%s/%s_%s"), Prefix, Prefix, List[Which]));
		}
	}
	else if (Rider->GetVelocity().SizeSquared2D() < FMath::Square(25.f))
	{
		const FName LoadoutIdle = EquippedWeapon == EScalebornRiderWeapon::GreatSword ? FName(TEXT("Mixamo/Great_Sword/Great_Sword_Idle"))
			: EquippedWeapon == EScalebornRiderWeapon::SwordShield ? FName(TEXT("Mixamo/Sword_And_Shield/Sword_And_Shield_Idle")) : NAME_None;
		const FName Crouch = EquippedWeapon == EScalebornRiderWeapon::GreatSword ? FName(TEXT("Mixamo/Great_Sword/Great_Sword_Crouching"))
			: EquippedWeapon == EScalebornRiderWeapon::SwordShield ? FName(TEXT("Mixamo/Sword_And_Shield/Sword_And_Shield_Crouch_Idle")) : NAME_None;
		Clip = bSneakHeld ? GetAssignedGameplayAnimation(Role(Equipment, TEXT("crouch")), Crouch)
			: GetAssignedGameplayAnimation(Role(Equipment, TEXT("idle")), LoadoutIdle);
		if (Clip.IsNone() && HasFirearm()) Clip = GetFirearmGait(0, false, false, bSneakHeld);
		// Let an active landing, weapon draw, or other one-shot finish before the idle starts.
		if (Clip.IsNone() && EquippedWeapon == EScalebornRiderWeapon::Torch && !bSneakHeld)
		{
			Clip = TEXT("Mannequin/Unarmed/MM_Idle");
		}
		if (LocomotionClip.IsNone() && IsPlayingNonLocomotion()) return false;
	}
	if (Clip.IsNone() && EquippedWeapon == EScalebornRiderWeapon::Polearm && !IsStaffEquipped() && SpearGrip != FirstTwoHandedGrip)
	{
		Clip = GetSpearGait(bMoving, bRunning, bSneakHeld);
		if (!bMoving && LocomotionClip.IsNone() && IsPlayingNonLocomotion()) return false;
	}
	if (IsPushingWheelbarrow())
	{
		Clip = UpdateWheelbarrowPose(DeltaTime, bMoving, Input);
	}
	if (CarriedCrate.IsValid())
	{
		Clip = bMoving ? ResolveGameplayAnimation(TEXT("Mixamo/Farming/Holding_Walk"))
			: ResolveGameplayAnimation(TEXT("Mixamo/Farming/Holding_Idle"));
	}
	if (Clip.IsNone()) return false;
	const UCharacterMovementComponent* Movement = Rider->GetCharacterMovement();
	const float BaseSpeed = LocomotionSpeed.Get(Movement->MaxWalkSpeed);
	const float Speed = !bMoving ? 0.f : IsPushingWheelbarrow() ? 155.f : CarriedCrate.IsValid() ? 180.f : bSneakHeld ? 145.f : bRunning ? FMath::Max(625.f, BaseSpeed) : FMath::Min(275.f, BaseSpeed);
	if (Animation->GetActiveRiderAnimation() != Clip && !Animation->PlayRiderAnimation(Clip, true, 1.f, true, true))
	{
		return false;
	}
	SetParagonMovement(HasFirearm() && bFirearmAimHeld && bMoving ? 165.f : Speed,
		(bMoving || (HasFirearm() && bFirearmAimHeld)) && !IsPushingWheelbarrow(), LookYaw, DeltaTime);
	LocomotionClip = Clip;
	if (bMoving && !IsPushingWheelbarrow() && !CarriedCrate.IsValid()) Animation->UpdateGroundLoopRate(Clip, DeltaTime);
	BackJogPhase = EBackJogPhase::None;
	bIdleTurnInitialized = false;
	return true;
}

FName UScalebornRiderActionComponent::GetGameplayDodge(double Side, bool bBack) const
{
	using namespace ScalebornRiderRoutes;
	const TCHAR* Key = FMath::Abs(Side) > 0.65 ? Directions[Side > 0.0 ? 2 : 6] : Directions[bBack ? 4 : 0];
	if (IsDualWielding()) return GetDualWieldClip(*FString::Printf(TEXT("Dodge%s"), Key));
	return GetAssignedGameplayAnimation(Role(GetGameplayEquipment(), TEXT("dodge"), Key));
}

FName UScalebornRiderActionComponent::GetGameplayBowAim() const
{
	using namespace ScalebornRiderRoutes;
	const FVector Velocity = Rider->GetActorTransform().InverseTransformVectorNoScale(Rider->GetVelocity());
	if (Velocity.SizeSquared2D() < FMath::Square(18.0))
	{
		return ResolveGameplayAnimation(TEXT("Fab/Archery/Ready"));
	}
	const TCHAR* Key = FMath::Abs(Velocity.Y) > FMath::Abs(Velocity.X) ? Directions[Velocity.Y > 0.0 ? 2 : 6]
		: Directions[Velocity.X < 0.0 ? 4 : 0];
	const FName DefaultClip(FString::Printf(TEXT("Mixamo/Pro_Longbow/Standing_Aim_Walk_%s"), Key));
	return GetAssignedGameplayAnimation(Role(TEXT("Bow"), TEXT("aim walk"), Key), DefaultClip);
}

FName UScalebornRiderActionComponent::GetRiderJumpAnimation() const
{
	using namespace ScalebornRiderRoutes;
	const TCHAR* GearName = GetGameplayEquipment();
	const bool bUnarmed = FCString::Stricmp(GearName, TEXT("Unarmed")) == 0;
	if (IsDualWielding()) return GetDualWieldClip(Rider->GetVelocity().SizeSquared2D() > FMath::Square(250.0) ? TEXT("JumpRun") : TEXT("Jump"));
	if (HasFirearm())
	{
		return GetAssignedGameplayAnimation(Role(GearName, TEXT("jump")), SelectFirearmJump(Rider->GetVelocity()));
	}
	const bool bDual = BladeStyle == EScalebornBladeStyle::Dual;
	const bool bRunning = Rider->GetVelocity().SizeSquared2D() > FMath::Square(430.0);
	if (EquippedWeapon == EScalebornRiderWeapon::Torch)
	{
		return GetAssignedGameplayAnimation(Role(GearName, bRunning ? TEXT("running jump") : TEXT("jump")),
			bRunning ? TEXT("Mixamo/Torch/Standing_Torch_Jump_Running") : TEXT("Mixamo/Torch/Standing_Torch_Jump"));
	}
	if (bUnarmed && bRunning)
	{
		return GetAssignedGameplayAnimation(Role(GearName, TEXT("running jump")), TEXT("Mixamo/Magic_Locomotion/Standing_Jump_Running"));
	}
	const FName Default = bUnarmed ? FName(TEXT("Mannequin/Unarmed/Jump/MM_Jump"))
		: bDual ? FName(TEXT("Combat/DualSword/Anim_Jump_Start"))
		: EquippedWeapon == EScalebornRiderWeapon::GreatSword ? FName(TEXT("Mixamo/Great_Sword/Great_Sword_Jump"))
		: EquippedWeapon == EScalebornRiderWeapon::SwordShield ? FName(TEXT("Mixamo/Sword_And_Shield/Sword_And_Shield_Jump")) : NAME_None;
	return GetAssignedGameplayAnimation(Role(GearName, TEXT("jump")), Default);
}

FName UScalebornRiderActionComponent::GetRiderFallAnimation() const
{
	using namespace ScalebornRiderRoutes;
	if (IsDualWielding()) return GetDualWieldClip(TEXT("Fall"));
	const FName FirearmFall = HasFirearm() ? GetFirearmMotion(TEXT("FallLoop")) : NAME_None;
	const FName Default = HasFirearm() ? (Animation->GetClipLength(FirearmFall) > 0.f ? FirearmFall : GetFirearmClip(TEXT("Jump_Fall_Loop"))) : EquippedWeapon == EScalebornRiderWeapon::Bow ? FName(TEXT("Mixamo/Pro_Longbow/Fall_A_Loop"))
		: BladeStyle == EScalebornBladeStyle::Dual ? FName(TEXT("Combat/DualSword/Anim_Jump_Loop"))
		: ResolveGameplayAnimation(TEXT("Fab/Recovery/FallLoop"));
	return GetAssignedGameplayAnimation(Role(GetGameplayEquipment(), TEXT("fall")), Default);
}

FName UScalebornRiderActionComponent::GetRiderLandingAnimation(FName DefaultClip, const FVector* ImpactVelocity, bool bHardLanding) const
{
	using namespace ScalebornRiderRoutes;
	const TCHAR* GearName = GetGameplayEquipment();
	if (IsDualWielding()) return GetDualWieldClip(bHardLanding ? TEXT("LandHard")
		: (ImpactVelocity ? *ImpactVelocity : Rider->GetVelocity()).SizeSquared2D() > FMath::Square(250.0) ? TEXT("LandRun") : TEXT("Land"));
	if (HasFirearm())
	{
		const FName Land = SelectFirearmJump(ImpactVelocity ? *ImpactVelocity : Rider->GetVelocity(), true, bHardLanding);
		return GetAssignedGameplayAnimation(Role(GearName, TEXT("land")), Land.IsNone() ? DefaultClip : Land);
	}
	const bool bBow = EquippedWeapon == EScalebornRiderWeapon::Bow;
	const bool bUnarmed = FCString::Stricmp(GearName, TEXT("Unarmed")) == 0;
	const bool bRunning = Rider->GetVelocity().SizeSquared2D() > FMath::Square(430.0);
	if (bRunning && EquippedWeapon == EScalebornRiderWeapon::Torch)
	{
		return GetAssignedGameplayAnimation(Role(GearName, TEXT("running land")), TEXT("Mixamo/Torch/Standing_Torch_Jump_Running_To_Standing_Idle"));
	}
	if (bRunning && (bBow || bUnarmed))
	{
		return GetAssignedGameplayAnimation(Role(GearName, TEXT("running land")), bBow
			? TEXT("Mixamo/Pro_Longbow/Fall_A_Land_To_Run_Forward") : TEXT("Mixamo/Magic_Locomotion/Standing_Jump_Running_Landing"));
	}
	const FName Default = bBow ? FName(TEXT("Mixamo/Pro_Longbow/Fall_A_Land_To_Standing_Idle_01"))
		: BladeStyle == EScalebornBladeStyle::Dual ? FName(TEXT("Combat/DualSword/Anim_Jump_End")) : DefaultClip;
	return GetAssignedGameplayAnimation(Role(GearName, TEXT("land")), Default);
}

bool UScalebornRiderActionComponent::HasGameplayGuard() const
{
	return GetGuardProfile().DamageMultiplier < 1.f;
}

UScalebornRiderActionComponent::FGuardProfile UScalebornRiderActionComponent::GetGuardProfile() const
{
	if (EquippedWeapon == EScalebornRiderWeapon::SwordShield) return {0.20f, true};
	if (HasFirearm() || EquippedWeapon == EScalebornRiderWeapon::Bow || EquippedWeapon == EScalebornRiderWeapon::Torch) return {};
	if (EquippedWeapon == EScalebornRiderWeapon::Knife) return {0.50f, false};
	if (HasDrawnBlades() || UsesSwordLoadout() || UsesDaggerMoveset() || EquippedWeapon == EScalebornRiderWeapon::Hammer
		|| EquippedWeapon == EScalebornRiderWeapon::Polearm) return {0.50f, true};
	if (EquippedWeapon == EScalebornRiderWeapon::None) return {0.68f, true};
	return {};
}

FName UScalebornRiderActionComponent::GetGameplayGuard(const TCHAR* Phase, FName DefaultClip, double Forward, double Side) const
{
	using namespace ScalebornRiderRoutes;
	const bool bStart = FCString::Stricmp(Phase, TEXT("guard start")) == 0;
	const bool bHit = FCString::Stricmp(Phase, TEXT("guard hit")) == 0;
	if (UsesDaggerMoveset())
	{
		if (bStart) return GetDualWieldClip(TEXT("GuardStart"));
		if (!bHit) return GetDualWieldClip(TEXT("GuardLoop"));
		return GetDualWieldClip(FMath::Abs(Side) > FMath::Abs(Forward)
			? (Side > 0.0 ? TEXT("GuardHitRight") : TEXT("GuardHitLeft")) : TEXT("GuardHit"));
	}
	if (EquippedWeapon == EScalebornRiderWeapon::GreatSword)
	{
		DefaultClip = bStart ? FName(TEXT("Mixamo/Great_Sword/Great_Sword_Blocking")) : bHit
			? FName(TEXT("Mixamo/Great_Sword/Great_Sword_Impact")) : FName(TEXT("Mixamo/Great_Sword/Great_Sword_Blocking_2"));
	}
	else if (EquippedWeapon == EScalebornRiderWeapon::SwordShield)
	{
		DefaultClip = bStart ? FName(TEXT("Mixamo/Sword_And_Shield/Sword_And_Shield_Block")) : bHit
			? FName(TEXT("Mixamo/Sword_And_Shield/Sword_And_Shield_Impact")) : FName(TEXT("Mixamo/Sword_And_Shield/Sword_And_Shield_Block_Idle"));
	}
	else if (EquippedWeapon == EScalebornRiderWeapon::Polearm)
	{
		DefaultClip = IsStaffEquipped() ? FName(TEXT("Fab/MotifectMartialArts/staff_block"))
			: FName(TEXT("Weapons/Spear/2Hand/Pose01/A_2H_Block_01"));
	}
	else if (EquippedWeapon == EScalebornRiderWeapon::Knife)
	{
		DefaultClip = PreferRiderClip(bStart || bHit ? FName(TEXT("Mixamo/Field_Combat/Block"))
			: FName(TEXT("Mixamo/Field_Combat/Block_Hold")), DefaultClip);
	}
	else if (EquippedWeapon == EScalebornRiderWeapon::None && !HasDrawnBlades())
	{
		DefaultClip = PreferRiderClip(bStart || bHit ? FName(TEXT("Mixamo/Field_Combat/Block"))
			: FName(TEXT("Mixamo/Field_Combat/Block_Hold")), DefaultClip);
		if (bStart)
			DefaultClip = PreferRiderClip(TEXT("Mixamo/Unarmed_Combat/Standing_Idle_To_Fight_Idle"), DefaultClip);
	}
	const TCHAR* HitSide = FMath::Abs(Side) > FMath::Abs(Forward) ? Directions[Side > 0.0 ? 2 : 6] : Directions[Forward < 0.0 ? 4 : 0];
	return GetAssignedGameplayAnimation(Role(GetGameplayEquipment(), Phase, bHit ? HitSide : TEXT("")), DefaultClip);
}

float UScalebornRiderActionComponent::ModifyIncomingDamage(float Damage, const AActor* Source) const
{
	if (IsPlayingExecution()) return 0.f;
	if (!bGuardHeld || !Rider || !Source || Source == Rider || !CanUseActions() || !IsOnFoot()) return Damage;
	const bool bGuarding = CombatAction == ECombatAction::Guard || CombatAction == ECombatAction::GuardIntro
		|| CombatAction == ECombatAction::GuardHit;
	const FVector Direction = (Source->GetActorLocation() - Rider->GetActorLocation()).GetSafeNormal2D();
	return bGuarding && FVector::DotProduct(Direction, Rider->GetActorForwardVector()) >= 0.4
		? Damage * GetGuardProfile().DamageMultiplier : Damage;
}

bool UScalebornRiderActionComponent::BeginLoadoutStrike(const FAttackRequest& Request, int32 Index)
{
	using namespace ScalebornRiderRoutes;
	const bool bGreat = EquippedWeapon == EScalebornRiderWeapon::GreatSword;
	const bool bAir = IsAirborne();
	const TCHAR* GearName = GetGameplayEquipment();
	const TCHAR* Kind = bAir && bGreat ? TEXT("air attack") : Request.bHeavy ? TEXT("heavy attack") : Request.bKick ? TEXT("kick") : TEXT("attack");
	const TCHAR* GreatSwordClips[] = {TEXT("Great_Sword_Attack"), TEXT("Great_Sword_Slash_2"), TEXT("Great_Sword_Slash_4")};
	const TCHAR* ShieldClips[] = {TEXT("Sword_And_Shield_Attack"), TEXT("Sword_And_Shield_Slash_2"), TEXT("Sword_And_Shield_Slash_4")};
	const TCHAR* Default = bGreat ? bAir ? TEXT("Great_Sword_Jump_Attack") : Request.bHeavy ? TEXT("Great_Sword_High_Spin_Attack")
		: Request.bKick ? TEXT("Great_Sword_Kick") : GreatSwordClips[Index % UE_ARRAY_COUNT(GreatSwordClips)]
		: Request.bHeavy ? TEXT("Sword_And_Shield_Attack_4")
		: Request.bKick ? TEXT("Sword_And_Shield_Kick") : ShieldClips[Index % UE_ARRAY_COUNT(ShieldClips)];
	const FName DefaultClip(FString::Printf(TEXT("Mixamo/%s/%s"), bGreat ? TEXT("Great_Sword") : TEXT("Sword_And_Shield"), Default));
	const FName Clip = GetAssignedGameplayAnimation(Role(GearName, Kind), DefaultClip);
	const float Length = Animation->GetClipLength(Clip);
	if (Length <= 0.f) return false;
	const float Duration = Request.bHeavy ? 1.15f : 0.95f;
	WeaponPackStrike = {Clip, FMath::Clamp(Length / Duration, 0.5f, 2.1f), 0.43f, 0.78f,
		Request.bKick ? 165.f : bGreat ? 250.f : 210.f, Request.bKick ? 18.f : Request.bHeavy ? 38.f : 26.f, Request.bHeavy};
	return BeginStrike(WeaponPackStrike, Index, Request.Facing);
}

FName UScalebornRiderActionComponent::GetGameplayHitReact(double Forward, double Side, FName DefaultClip) const
{
	using namespace ScalebornRiderRoutes;
	const TCHAR* HitSide = FMath::Abs(Side) > FMath::Abs(Forward) ? Directions[Side > 0.0 ? 2 : 6] : Directions[Forward < 0.0 ? 4 : 0];
	const TCHAR* Equipment = GetGameplayEquipment();
	if (UsesSwordLoadout())
	{
		const FName ForwardClip = GetAssignedGameplayAnimation(Role(Equipment, TEXT("hit"), Directions[0]), DefaultClip);
		return GetAssignedGameplayAnimation(Role(Equipment, TEXT("hit"), HitSide), ForwardClip);
	}
	return GetAssignedGameplayAnimation(Role(Equipment, TEXT("hit"), HitSide), DefaultClip);
}

bool UScalebornRiderActionComponent::IsOneHandedSpearGrip() const
{
	return EquippedWeapon == EScalebornRiderWeapon::Polearm && !IsStaffEquipped() && SpearGrip < ScalebornRiderRoutes::FirstTwoHandedGrip;
}

void UScalebornRiderActionComponent::ChangeSpearGrip(bool bReverse)
{
	using namespace ScalebornRiderRoutes;
	if (!CanUseActions() || !IsOnFoot() || CombatAction != ECombatAction::None || FishingPhase != EScalebornFishingPhase::Idle
		|| EquippedWeapon != EScalebornRiderWeapon::Polearm || IsStaffEquipped()) return;

	const int32 Count = UE_ARRAY_COUNT(SpearGrips);
	int32 Destination = (SpearGrip + (bReverse ? Count - 1 : 1)) % Count;
	FName Selected = GetAssignedGameplayAnimation(SpearTransferRole(SpearGrips[SpearGrip]));
	FString From, To;
	if (ParseSpearTransfer(Selected.ToString(), From, To))
	{
		for (int32 Index = 0; Index < Count; ++Index)
		{
			if (To == SpearGrips[Index])
			{
				Destination = Index;
				break;
			}
		}
	}
	const FString Transition = FString::Printf(TEXT("%s_to_%s"), SpearGrips[SpearGrip], SpearGrips[Destination]);
	const FString Folder = SpearFolder(SpearGrip);
	const FName Body(FString::Printf(TEXT("Weapons/Spear/%s/A_%s"), *Folder, *Transition));
	const float Duration = Animation->GetClipLength(Body);
	if (Duration <= 0.f || !BeginCombat(ECombatAction::SpearGripChange, Body, false, 1.15f, true)) return;
	PendingSpearGrip = Destination;
	Rider->GetCharacterMovement()->StopMovementImmediately();
	const FName Companion(FString::Printf(TEXT("Weapons/SpearProp/%s/A_SpearIK_%s"), *Folder, *Transition));
	UAnimSequence* Sequence = Animation->GetSpearPropClip(Selected);
	if (!Sequence) Sequence = Animation->GetSpearPropClip(Companion);
	if (Sequence)
	{
		ShowSpearAnimation(*Sequence, 1.15f * Sequence->GetPlayLength() / Duration);
	}
}

FName UScalebornRiderActionComponent::GetSpearGait(bool bMoving, bool bRunning, bool bSneaking) const
{
	using namespace ScalebornRiderRoutes;
	const TCHAR* Label = bMoving ? bRunning ? TEXT("run") : TEXT("walk") : bSneaking ? TEXT("Crouch") : TEXT("Idle");
	const TCHAR* Grip = SpearGrips[SpearGrip];
	const FString Hand(2, Grip);
	return FName(FString::Printf(TEXT("Weapons/Spear/%s/A_%s_%s_%s"), *SpearFolder(SpearGrip), *Hand, Label, Grip + 2));
}

bool UScalebornRiderActionComponent::BeginSpearGripStrike(const FAttackRequest& Request, int32 Index)
{
	using namespace ScalebornRiderRoutes;
	if (SpearGrip == FirstTwoHandedGrip) return false;
	const TCHAR* Grip = SpearGrips[SpearGrip];
	const FString Hand(2, Grip);
	const TCHAR* Label = Index % 2 == 0 ? TEXT("Thrust") : TEXT("Jab");
	const FName Clip(FString::Printf(TEXT("Weapons/Spear/%s/A_%s_%s_%s_Mid"), *SpearFolder(SpearGrip), *Hand, Grip + 2, Label));
	const float Length = Animation->GetClipLength(Clip);
	if (Length <= 0.f) return false;

	const bool bOneHand = SpearGrip < FirstTwoHandedGrip;
	const float Rate = FMath::Clamp(Length / (bOneHand ? 0.75f : 0.95f), 0.5f, 1.85f);
	WeaponPackStrike = {Clip, Rate, 0.43f, 0.78f, bOneHand ? 260.f : 285.f, bOneHand ? 25.f : 30.f};
	if (!BeginStrike(WeaponPackStrike, Index, Request.Facing)) return false;
	bPackOneHandedSpear = bOneHand;
	PlaySpearCompanion(Clip, Rate);
	return true;
}
