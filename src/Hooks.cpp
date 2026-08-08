#include "Hooks.h"

#include "Manager.h"

namespace CinematicCamera::Hooks
{
	namespace
	{
		using CallbackFn = RE::FxDelegateHandler::CallbackFn;

		CallbackFn* originalExecuteCommand{ nullptr };

		std::string_view Trim(std::string_view a_text)
		{
			const auto first = a_text.find_first_not_of(" \t\r\n");
			if (first == std::string_view::npos) {
				return {};
			}

			const auto last = a_text.find_last_not_of(" \t\r\n");
			return a_text.substr(first, last - first + 1);
		}

		bool EqualsIgnoreCase(std::string_view a_lhs, std::string_view a_rhs)
		{
			return a_lhs.size() == a_rhs.size() &&
			       std::ranges::equal(a_lhs, a_rhs, [](char a_lhsChar, char a_rhsChar) {
				       return std::tolower(static_cast<unsigned char>(a_lhsChar)) ==
				              std::tolower(static_cast<unsigned char>(a_rhsChar));
			       });
		}

		void Print(std::string_view a_message)
		{
			if (const auto consoleLog = RE::ConsoleLog::GetSingleton()) {
				consoleLog->Print("%.*s", static_cast<int>(a_message.size()), a_message.data());
			}
		}

		bool HandleCameraCommand(std::string_view a_command)
		{
			a_command = Trim(a_command);

			const auto separator = a_command.find_first_of(" \t");
			const auto commandName = a_command.substr(0, separator);
			const bool freezeCommand = EqualsIgnoreCase(commandName, "freezecam");
			const bool releaseCommand =
				EqualsIgnoreCase(commandName, "releasecamera") ||
				EqualsIgnoreCase(commandName, "releasecam");
			const bool followCommand =
				EqualsIgnoreCase(commandName, "followcamera") ||
				EqualsIgnoreCase(commandName, "followcam");
			if (!freezeCommand && !releaseCommand && !followCommand) {
				return false;
			}

			auto& manager = Manager::GetSingleton();
			bool  success = false;

			if (separator == std::string_view::npos) {
				success = freezeCommand ?
					manager.Toggle() :
					(releaseCommand ?
						 manager.ToggleReleased() :
						 manager.ToggleFollowing());
			} else {
				const auto argument = Trim(a_command.substr(separator + 1));
				if (EqualsIgnoreCase(argument, "on") || argument == "1") {
					success = freezeCommand ?
						manager.SetEnabled(true) :
						(releaseCommand ?
							 manager.SetReleasedEnabled(true) :
							 manager.SetFollowingEnabled(true));
				} else if (EqualsIgnoreCase(argument, "off") || argument == "0") {
					success = freezeCommand ?
						manager.SetEnabled(false) :
						(releaseCommand ?
							 manager.SetReleasedEnabled(false) :
							 manager.SetFollowingEnabled(false));
				} else {
					Print(freezeCommand ?
						"Cinematic Camera usage: freezecam [on|off]" :
						(releaseCommand ?
							 "Cinematic Camera usage: releasecamera [on|off]" :
							 "Cinematic Camera usage: followcamera [on|off]"));
					return true;
				}
			}

			if (!success) {
				Print("Cinematic Camera could not access the player camera.");
			} else if (freezeCommand) {
				Print(manager.IsEnabled() ? "Freeze Camera enabled." : "Freeze Camera disabled.");
			} else if (releaseCommand) {
				Print(manager.IsReleased() ? "ReleaseCamera enabled." : "ReleaseCamera disabled.");
			} else {
				Print(manager.IsFollowing() ? "FollowCamera enabled." : "FollowCamera disabled.");
			}
			return true;
		}

		void ExecuteCommand(const RE::FxDelegateArgs& a_args)
		{
			if (a_args.GetArgCount() > 0 && a_args[0].IsString()) {
				const auto command = a_args[0].GetString();
				if (command && HandleCameraCommand(command)) {
					return;
				}
			}

			if (originalExecuteCommand) {
				originalExecuteCommand(a_args);
			}
		}

		class ConsoleCallbackProcessor final : public RE::FxDelegateHandler::CallbackProcessor
		{
		public:
			explicit ConsoleCallbackProcessor(CallbackProcessor* a_original) :
				original(a_original)
			{}

			void Process(const RE::GString& a_methodName, CallbackFn* a_method) override
			{
				const auto methodName = static_cast<std::string_view>(a_methodName);
				if (EqualsIgnoreCase(methodName, "executeCommand")) {
					originalExecuteCommand = a_method;
					original->Process(a_methodName, ExecuteCommand);
				} else {
					original->Process(a_methodName, a_method);
				}
			}

		private:
			CallbackProcessor* original;
		};

		struct ConsoleAcceptHook
		{
			static void Thunk(RE::Console* a_console, RE::FxDelegateHandler::CallbackProcessor* a_processor)
			{
				ConsoleCallbackProcessor processor(a_processor);
				original(a_console, std::addressof(processor));
			}

			static inline REL::Relocation<decltype(Thunk)> original;
		};

		struct PlayerControlsInputHook
		{
			struct ButtonRestore
			{
				RE::ButtonEvent* event;
				RE::BSFixedString userEvent;
			};

			struct ThumbstickRestore
			{
				RE::ThumbstickEvent* event;
				float x;
				float y;
			};

			static bool IsMovementEvent(
				const RE::BSFixedString& a_event,
				const RE::UserEvents& a_userEvents)
			{
				return a_event == a_userEvents.forward ||
				       a_event == a_userEvents.back ||
				       a_event == a_userEvents.strafeLeft ||
				       a_event == a_userEvents.strafeRight;
			}

			static void ObserveButton(
				RE::ButtonEvent& a_button,
				const RE::UserEvents& a_userEvents,
				Manager& a_manager)
			{
				const auto device = a_button.GetDevice();
				const auto& userEvent = a_button.GetUserEvent();

				if (userEvent == a_userEvents.forward) {
					a_manager.SetMovementButtonState(
						Manager::MovementButton::kForward,
						a_button.IsPressed());
				} else if (userEvent == a_userEvents.back) {
					a_manager.SetMovementButtonState(
						Manager::MovementButton::kBack,
						a_button.IsPressed());
				} else if (userEvent == a_userEvents.strafeLeft) {
					a_manager.SetMovementButtonState(
						Manager::MovementButton::kLeft,
						a_button.IsPressed());
				} else if (userEvent == a_userEvents.strafeRight) {
					a_manager.SetMovementButtonState(
						Manager::MovementButton::kRight,
						a_button.IsPressed());
				} else if (userEvent == a_userEvents.jump) {
					a_manager.SetVerticalMovementState(true, a_button.IsPressed());
				} else if (userEvent == a_userEvents.sneak) {
					a_manager.SetVerticalMovementState(false, a_button.IsPressed());
				}

				if (device == RE::INPUT_DEVICE::kGamepad &&
					!a_manager.IsInputManagerAvailable()) {
					const auto id = a_button.GetIDCode();
					const auto xInputLB = static_cast<std::uint32_t>(
						RE::BSWin32GamepadDevice::Key::kLeftShoulder);
					const auto orbisLB = static_cast<std::uint32_t>(
						RE::BSPCOrbisGamepadDevice::Key::kPS3_LB);
					if (id == xInputLB || id == orbisLB) {
						a_manager.SetGamepadModifierState(a_button.IsPressed());
					}
				}
			}

			static bool ShouldSuppressButton(
				const RE::ButtonEvent& a_button,
				const RE::UserEvents& a_userEvents,
				bool a_keyboardCapture,
				bool a_gamepadCapture,
				bool a_managedInput)
			{
				const auto device = a_button.GetDevice();
				const auto id = a_button.GetIDCode();
				const auto& userEvent = a_button.GetUserEvent();

				if (a_keyboardCapture && device == RE::INPUT_DEVICE::kKeyboard) {
					if (a_managedInput) {
						return IsMovementEvent(userEvent, a_userEvents) ||
						       userEvent == a_userEvents.jump ||
						       userEvent == a_userEvents.sneak;
					}

					const bool cameraKey =
						id == RE::BSKeyboardDevice::Key::kLeftAlt ||
						id == RE::BSKeyboardDevice::Key::kSpacebar ||
						id == RE::BSKeyboardDevice::Key::kLeftControl ||
						id == RE::BSKeyboardDevice::Key::kRightControl;
					return cameraKey || IsMovementEvent(userEvent, a_userEvents);
				}

				if (a_gamepadCapture && device == RE::INPUT_DEVICE::kGamepad) {
					if (a_managedInput) {
						return IsMovementEvent(userEvent, a_userEvents) ||
						       userEvent == a_userEvents.jump ||
						       userEvent == a_userEvents.sneak ||
						       userEvent == a_userEvents.sprint;
					}

					const auto xInputLB = static_cast<std::uint32_t>(
						RE::BSWin32GamepadDevice::Key::kLeftShoulder);
					const auto orbisLB = static_cast<std::uint32_t>(
						RE::BSPCOrbisGamepadDevice::Key::kPS3_LB);
					return id == xInputLB ||
					       id == orbisLB ||
					       IsMovementEvent(userEvent, a_userEvents);
				}

				return false;
			}

			static RE::BSEventNotifyControl Thunk(
				RE::PlayerControls* a_playerControls,
				RE::InputEvent* const* a_events,
				RE::BSTEventSource<RE::InputEvent*>* a_eventSource)
			{
				auto& manager = Manager::GetSingleton();
				const auto userEvents = RE::UserEvents::GetSingleton();

				if (a_events && *a_events && userEvents) {
					// First observe the complete batch so a modifier press and
					// movement from the same frame are routed together.
					for (auto* event = *a_events; event; event = event->next) {
						if (auto* button = event->AsButtonEvent()) {
							ObserveButton(*button, *userEvents, manager);
						} else if (auto* thumbstick = event->AsThumbstickEvent();
							       thumbstick && thumbstick->IsLeft()) {
							manager.SetLeftStickInput(
								thumbstick->xValue,
								thumbstick->yValue);
						}
					}

					const bool keyboardCapture =
						manager.IsKeyboardCameraControlActive();
					const bool gamepadCapture =
						manager.IsGamepadCameraControlActive();
					const bool managedInput =
						manager.IsInputManagerAvailable();

					if (keyboardCapture || gamepadCapture) {
						std::vector<ButtonRestore> buttonRestores;
						std::vector<ThumbstickRestore> thumbstickRestores;
						buttonRestores.reserve(8);
						thumbstickRestores.reserve(1);

						static const RE::BSFixedString emptyEvent;
						for (auto* event = *a_events; event; event = event->next) {
							if (auto* button = event->AsButtonEvent();
								button && ShouldSuppressButton(
									*button,
									*userEvents,
									keyboardCapture,
									gamepadCapture,
									managedInput)) {
								buttonRestores.push_back(
									{ button, button->GetUserEvent() });
								button->SetUserEvent(emptyEvent);
							} else if (
								gamepadCapture &&
								(event->GetEventType() ==
									RE::INPUT_EVENT_TYPE::kThumbstick)) {
								auto* thumbstick = event->AsThumbstickEvent();
								if (thumbstick && thumbstick->IsLeft()) {
									thumbstickRestores.push_back({
										thumbstick,
										thumbstick->xValue,
										thumbstick->yValue });
									thumbstick->xValue = 0.0F;
									thumbstick->yValue = 0.0F;
								}
							}
						}

						// Clear input already accumulated before the modifier
						// was pressed, preventing one-frame or stuck movement.
						a_playerControls->data.moveInputVec = {};
						a_playerControls->data.prevMoveVec = {};

						const auto result =
							original(a_playerControls, a_events, a_eventSource);

						for (auto& restore : buttonRestores) {
							restore.event->SetUserEvent(restore.userEvent);
						}
						for (auto& restore : thumbstickRestores) {
							restore.event->xValue = restore.x;
							restore.event->yValue = restore.y;
						}
						return result;
					}
				}

				return original(a_playerControls, a_events, a_eventSource);
			}

			static inline REL::Relocation<decltype(Thunk)> original;
		};

		struct CameraUpdateHook
		{
			static void Thunk(RE::TESCamera* a_camera)
			{
				original(a_camera);
				Manager::GetSingleton().ApplyCameraTransform();
			}

			static inline REL::Relocation<decltype(Thunk)> original;
		};

		struct VRCameraUpdateHook
		{
			static void Thunk(RE::PlayerCamera* a_camera)
			{
				original(a_camera);
				Manager::GetSingleton().ApplyCameraTransform();
			}

			static inline REL::Relocation<decltype(Thunk)> original;
		};
	}

	void Install()
	{
		static bool installed = false;
		if (installed) {
			return;
		}
		installed = true;

		REL::Relocation consoleVTable{ RE::Console::VTABLE[0] };
		ConsoleAcceptHook::original = consoleVTable.write_vfunc(1, ConsoleAcceptHook::Thunk);

		REL::Relocation playerControlsVTable{ RE::PlayerControls::VTABLE[0] };
		PlayerControlsInputHook::original =
			playerControlsVTable.write_vfunc(1, PlayerControlsInputHook::Thunk);

		if (REL::Module::IsVR()) {
			REL::Relocation cameraVTable{ RE::PlayerCamera::VTABLE[0] };
			VRCameraUpdateHook::original = cameraVTable.write_vfunc(2, VRCameraUpdateHook::Thunk);
		} else {
			SKSE::AllocTrampoline(14);
			auto& trampoline = SKSE::GetTrampoline();

			const REL::Relocation playerCameraUpdate{ REL::RelocationID(49852, 50784) };
			CameraUpdateHook::original = trampoline.write_call<5>(
				playerCameraUpdate.address() + REL::Relocate(0x1A6, 0x1A6),
				CameraUpdateHook::Thunk);
		}

		logger::info("Cinematic Camera console, player input, and camera hooks installed");
	}
}
