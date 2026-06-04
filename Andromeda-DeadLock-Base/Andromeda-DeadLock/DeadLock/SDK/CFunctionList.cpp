#include "CFunctionList.hpp"

static CFunctionList g_CFunctionList{};

auto CFunctionList::OnInit() -> bool
{
	std::vector vPatterns =
	{
		&CSkeletonInstance_CalcWorldSpaceBones,
		&ScreenTransform,
		&CCitadelInput_GetViewAngles,
		&CGameEntitySystem_GetBaseEntity,
		&CGameEntitySystem_GetLocalCitadelPlayerController,
		&IGameEvent_GetName,
		&GetCUserCmdTick,
		&GetCUserCmdArray,
		&GetCUserCmdBySequenceNumber,
		&C_EnvSky_Update,
		&C_BaseEntity_GetBoneIdByName,
		&C_BaseEntity_GetHitBoxSet,
		&g_CCitadelCameraManager,
		&C_BaseEntity_ComputeHitboxBounds,
		&CMaterialSystem2_CreateMaterial,
		&KeyValues3_LoadKV3,
		&CAbilityProperty_ComputeValue,
		&CAbilityProperty_ComputeScaled,
		&QueryEntityStat,
		&QueryEntityStatVs,
		&GetAbilityServiceContext,
	};

	auto Searched = true;

	for (auto& Pattern : vPatterns)
	{
		if (!Pattern->Search())
			Searched = false;
	}

	return Searched;
}

auto GetFunctionList() -> CFunctionList*
{
	return &g_CFunctionList;
}
