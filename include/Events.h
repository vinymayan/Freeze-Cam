#pragma once

#include "Settings.h"

#include <array>
#include <unordered_set>

namespace CinematicCamera
{
	class InputManagerListener final :
		public RE::BSTEventSink<SKSE::ModCallbackEvent>
	{
	public:
		static InputManagerListener& GetSingleton();

		void Register();
		void Reset();

		RE::BSEventNotifyControl ProcessEvent(
			const SKSE::ModCallbackEvent* a_event,
			RE::BSTEventSource<SKSE::ModCallbackEvent>* a_source) override;

	private:
		void UpdateContinuousStates();

		std::array<
			std::unordered_set<int>,
			InputSettings::kInputSlotCount> activeActions;
		bool registered{ false };
	};
}
