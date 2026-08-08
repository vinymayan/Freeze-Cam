#pragma once

#include "InputManagerAPI.h"
#include "SKSEMCP/SKSEMenuFramework.hpp"

#include <array>
#include <rapidjson/document.h>
#include <string>
#include <vector>

namespace CinematicCamera::InputSettings
{
	enum class InputSlot : std::uint8_t
	{
		kReleaseToggle,
		kFreezeToggle,
		kFollowToggle,
		kForward,
		kBack,
		kLeft,
		kRight,
		kUp,
		kDown,
		kTotal
	};

	inline constexpr auto kInputSlotCount =
		static_cast<std::size_t>(InputSlot::kTotal);
	inline std::array<std::vector<int>, kInputSlotCount> actionIDs;
	inline std::array<std::vector<int>, kInputSlotCount> motionIDs;
	inline std::uint32_t defaultInputSchemaVersion{ 0 };

	[[nodiscard]] inline std::vector<int>& Actions(InputSlot a_slot)
	{
		return actionIDs[static_cast<std::size_t>(a_slot)];
	}

	[[nodiscard]] inline std::vector<int>& Motions(InputSlot a_slot)
	{
		return motionIDs[static_cast<std::size_t>(a_slot)];
	}
}

namespace CinematicCamera::MovementSettings
{
	inline bool moveOnFreeze{ true };
	inline bool moveOnRelease{ true };
	inline bool moveOnFollow{ true };
}

namespace CinematicCamera::FollowSettings
{
	inline float yawSpeed{ 3.0F };
	inline float pitchSpeed{ 3.0F };
	inline float targetHeightOffset{ 0.0F };
}

namespace CinematicCamera::ModMenu
{
	void Register();
	void Render();
	void LoadLanguage();
	void LoadSettings();
	void SaveSettings();
	void EnsureDefaultInputs();
	void RegisterAllInputs();
	void UnregisterAllInputs();
	void RegisterTweenPauseControl();
	void ApplyTweenPauseUpdate(std::string_view a_payload);

	[[nodiscard]] const char* GetLoc(
		const std::string& a_key,
		const char* a_fallback);
}
