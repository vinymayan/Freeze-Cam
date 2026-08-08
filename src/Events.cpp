#include "Events.h"

#include "InputManagerAPI.h"
#include "Manager.h"
#include "Settings.h"

namespace CinematicCamera
{
	namespace
	{
		using InputSlot = InputSettings::InputSlot;

		bool Contains(const std::vector<int>& a_values, int a_value)
		{
			return std::ranges::find(a_values, a_value) != a_values.end();
		}

		bool IsToggle(InputSlot a_slot)
		{
			return a_slot == InputSlot::kReleaseToggle ||
			       a_slot == InputSlot::kFreezeToggle ||
			       a_slot == InputSlot::kFollowToggle;
		}

		void ToggleMode(InputSlot a_slot, Manager& a_manager)
		{
			if (a_slot == InputSlot::kReleaseToggle) {
				a_manager.ToggleReleased();
			} else if (a_slot == InputSlot::kFreezeToggle) {
				a_manager.Toggle();
			} else if (a_slot == InputSlot::kFollowToggle) {
				a_manager.ToggleFollowing();
			}
		}
	}

	InputManagerListener& InputManagerListener::GetSingleton()
	{
		static InputManagerListener singleton;
		return singleton;
	}

	void InputManagerListener::Register()
	{
		if (registered) {
			return;
		}

		if (const auto source = SKSE::GetModCallbackEventSource()) {
			source->AddEventSink(this);
			registered = true;
			logger::info("Input Manager callback listener registered");
		}
	}

	void InputManagerListener::Reset()
	{
		for (auto& actions : activeActions) {
			actions.clear();
		}
		UpdateContinuousStates();
	}

	RE::BSEventNotifyControl InputManagerListener::ProcessEvent(
		const SKSE::ModCallbackEvent* a_event,
		RE::BSTEventSource<SKSE::ModCallbackEvent>*)
	{
		if (!a_event) {
			return RE::BSEventNotifyControl::kContinue;
		}

		const std::string_view eventName = a_event->eventName.c_str();
		const auto inputID = static_cast<int>(a_event->numArg);

		if (eventName == "TweenPauseReady") {
			InputManagerAPI::RequestAPIDirect();
			if (InputManagerAPI::API) {
				Manager::GetSingleton().SetInputManagerAvailable(true);
				ModMenu::Register();
				const auto reconcile = [] {
					// Run after the current callback dispatch so every mod that
					// received TweenPauseReady can publish/create its Actions
					// before Cinematic Camera searches for compatible mappings.
					ModMenu::UnregisterAllInputs();
					ModMenu::EnsureDefaultInputs();
					ModMenu::RegisterAllInputs();
					ModMenu::RegisterTweenPauseControl();
					logger::info(
						"TweenPauseReady received; Cinematic Camera controls registered");
				};
				if (const auto tasks = SKSE::GetTaskInterface()) {
					tasks->AddTask(reconcile);
				} else {
					reconcile();
				}
			}
			return RE::BSEventNotifyControl::kContinue;
		}

		if (eventName == "TweenPause_ControlUpdated") {
			ModMenu::ApplyTweenPauseUpdate(a_event->strArg.c_str());
			Reset();
			return RE::BSEventNotifyControl::kContinue;
		}

		if (!InputManagerAPI::API) {
			return RE::BSEventNotifyControl::kContinue;
		}
		auto& manager = Manager::GetSingleton();
		for (std::size_t index = 0;
			 index < InputSettings::kInputSlotCount;
			 ++index) {
			const auto slot = static_cast<InputSlot>(index);

			if (eventName == "InputManager_ActionTriggered" &&
				Contains(InputSettings::Actions(slot), inputID)) {
				if (IsToggle(slot)) {
					// Tap Actions are pulses and intentionally have no Release.
					// Every new Trigger therefore represents one complete switch.
					ToggleMode(slot, manager);
					continue;
				}
				auto& active = activeActions[index];
				if (!active.empty()) {
					// Tap has no Release: a second Trigger stops a movement that
					// is still active, even when it comes from another Action ID
					// mapped to the same direction. Hold still stops on Release.
					active.clear();
				} else {
					active.insert(inputID);
				}
			} else if (
				eventName == "InputManager_ActionReleased" &&
				Contains(InputSettings::Actions(slot), inputID)) {
				if (!IsToggle(slot)) {
					activeActions[index].erase(inputID);
				}
			} else if (
				eventName == "InputManager_MotionTriggered" &&
				Contains(InputSettings::Motions(slot), inputID)) {
				if (IsToggle(slot)) {
					ToggleMode(slot, manager);
				}
			}
		}
		UpdateContinuousStates();

		return RE::BSEventNotifyControl::kContinue;
	}

	void InputManagerListener::UpdateContinuousStates()
	{
		auto& manager = Manager::GetSingleton();
		const auto active = [&](InputSlot a_slot) {
			return !activeActions[static_cast<std::size_t>(a_slot)].empty();
		};

		manager.SetManagedMovementState(
			Manager::MovementButton::kForward,
			active(InputSlot::kForward));
		manager.SetManagedMovementState(
			Manager::MovementButton::kBack,
			active(InputSlot::kBack));
		manager.SetManagedMovementState(
			Manager::MovementButton::kLeft,
			active(InputSlot::kLeft));
		manager.SetManagedMovementState(
			Manager::MovementButton::kRight,
			active(InputSlot::kRight));
		manager.SetManagedVerticalMovementState(
			true,
			active(InputSlot::kUp));
		manager.SetManagedVerticalMovementState(
			false,
			active(InputSlot::kDown));
	}
}
