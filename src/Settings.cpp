#include "Settings.h"

#include "Events.h"

#include <filesystem>
#include <fstream>
#include <rapidjson/prettywriter.h>
#include <rapidjson/stringbuffer.h>
#include <rapidjson/writer.h>
#include <sstream>
#include <unordered_map>

namespace ImGui = ImGuiMCP;

namespace CinematicCamera::ModMenu
{
	namespace
	{
		using InputSlot = InputSettings::InputSlot;

		constexpr const char* kModName = "Cinematic Camera";
		constexpr const char* kModDirectory = "Data/Viny Mods/Cinematic Camera";
		constexpr const char* kSettingsPath =
			"Data/Viny Mods/Cinematic Camera/Settings.json";
		constexpr const char* kLanguagePath =
			"Data/Viny Mods/Cinematic Camera/Language.json";
		constexpr std::uint32_t kMouseOffset = 256;
		constexpr std::uint32_t kGamepadOffset = 266;
		constexpr std::uint32_t kInputSchemaVersion = 3;
		constexpr int kHold = 2;
		constexpr int kPress = 4;

		struct InputDescriptor
		{
			InputSlot slot;
			const char* jsonBase;
			const char* actionID;
			const char* locKey;
			const char* fallbackLabel;
			bool acceptsMotion;
			std::uint32_t pcMainKey;
			std::uint32_t pcModifierKey;
			std::uint32_t gamepadMainKey;
			std::uint32_t gamepadModifierKey;
		};

		constexpr std::array<InputDescriptor, InputSettings::kInputSlotCount>
			kInputs{ {
				{ InputSlot::kReleaseToggle,
					"ReleaseToggle",
					"ReleaseCameraToggle",
					"input.release_toggle",
					"Release Camera On / Off",
					true,
					0,
					0,
					0,
					0 },
				{ InputSlot::kFreezeToggle,
					"FreezeToggle",
					"FreezeCameraToggle",
					"input.freeze_toggle",
					"Freeze Camera On / Off",
					true,
					0,
					0,
					0,
					0 },
				{ InputSlot::kFollowToggle,
					"FollowToggle",
					"FollowCameraToggle",
					"input.follow_toggle",
					"Follow Camera On / Off",
					true,
					0,
					0,
					0,
					0 },
				{ InputSlot::kForward,
					"MoveForward",
					"ReleaseCameraMoveForward",
					"input.move_forward",
					"Move Camera Forward",
					false,
					RE::BSKeyboardDevice::Keys::kW,
					RE::BSKeyboardDevice::Keys::kLeftAlt,
					InputManagerAPI::VKEY_DIR_UP,
					RE::BSWin32GamepadDevice::Keys::kLeftShoulder +
						kGamepadOffset },
				{ InputSlot::kBack,
					"MoveBack",
					"ReleaseCameraMoveBack",
					"input.move_back",
					"Move Camera Back",
					false,
					RE::BSKeyboardDevice::Keys::kS,
					RE::BSKeyboardDevice::Keys::kLeftAlt,
					InputManagerAPI::VKEY_DIR_DOWN,
					RE::BSWin32GamepadDevice::Keys::kLeftShoulder +
						kGamepadOffset },
				{ InputSlot::kLeft,
					"MoveLeft",
					"ReleaseCameraMoveLeft",
					"input.move_left",
					"Move Camera Left",
					false,
					RE::BSKeyboardDevice::Keys::kA,
					RE::BSKeyboardDevice::Keys::kLeftAlt,
					InputManagerAPI::VKEY_DIR_LEFT,
					RE::BSWin32GamepadDevice::Keys::kLeftShoulder +
						kGamepadOffset },
				{ InputSlot::kRight,
					"MoveRight",
					"ReleaseCameraMoveRight",
					"input.move_right",
					"Move Camera Right",
					false,
					RE::BSKeyboardDevice::Keys::kD,
					RE::BSKeyboardDevice::Keys::kLeftAlt,
					InputManagerAPI::VKEY_DIR_RIGHT,
					RE::BSWin32GamepadDevice::Keys::kLeftShoulder +
						kGamepadOffset },
				{ InputSlot::kUp,
					"MoveUp",
					"ReleaseCameraMoveUp",
					"input.move_up",
					"Move Camera Up",
					false,
					RE::BSKeyboardDevice::Keys::kSpacebar,
					RE::BSKeyboardDevice::Keys::kLeftAlt,
					RE::BSWin32GamepadDevice::Keys::kY + kGamepadOffset,
					RE::BSWin32GamepadDevice::Keys::kLeftShoulder +
						kGamepadOffset },
				{ InputSlot::kDown,
					"MoveDown",
					"ReleaseCameraMoveDown",
					"input.move_down",
					"Move Camera Down",
					false,
					RE::BSKeyboardDevice::Keys::kLeftControl,
					RE::BSKeyboardDevice::Keys::kLeftAlt,
					RE::BSWin32GamepadDevice::Keys::kA + kGamepadOffset,
					RE::BSWin32GamepadDevice::Keys::kLeftShoulder +
						kGamepadOffset }
			} };
		struct KeyOption
		{
			std::uint32_t id;
			const char* name;
		};

		bool menuRegistered{ false };
		bool settingsLoaded{ false };
		std::unordered_map<std::string, std::string> language;

		const std::vector<KeyOption>& PCKeys()
		{
			using K = RE::BSKeyboardDevice::Keys;
			using M = RE::BSWin32MouseDevice::Keys;
			static const std::vector<KeyOption> keys{
				{ 0, "None" },
				{ M::kLeftButton + kMouseOffset, "Mouse 1 (Left)" },
				{ M::kRightButton + kMouseOffset, "Mouse 2 (Right)" },
				{ M::kMiddleButton + kMouseOffset, "Mouse 3 (Middle)" },
				{ M::kButton3 + kMouseOffset, "Mouse 4" },
				{ M::kButton4 + kMouseOffset, "Mouse 5" },
				{ M::kButton5 + kMouseOffset, "Mouse 6" },
				{ M::kButton6 + kMouseOffset, "Mouse 7" },
				{ M::kButton7 + kMouseOffset, "Mouse 8" },
				{ M::kWheelUp + kMouseOffset, "Mouse Wheel Up" },
				{ M::kWheelDown + kMouseOffset, "Mouse Wheel Down" },
				{ K::kA, "A" }, { K::kB, "B" }, { K::kC, "C" },
				{ K::kD, "D" }, { K::kE, "E" }, { K::kF, "F" },
				{ K::kG, "G" }, { K::kH, "H" }, { K::kI, "I" },
				{ K::kJ, "J" }, { K::kK, "K" }, { K::kL, "L" },
				{ K::kM, "M" }, { K::kN, "N" }, { K::kO, "O" },
				{ K::kP, "P" }, { K::kQ, "Q" }, { K::kR, "R" },
				{ K::kS, "S" }, { K::kT, "T" }, { K::kU, "U" },
				{ K::kV, "V" }, { K::kW, "W" }, { K::kX, "X" },
				{ K::kY, "Y" }, { K::kZ, "Z" },
				{ K::kNum1, "1" }, { K::kNum2, "2" },
				{ K::kNum3, "3" }, { K::kNum4, "4" },
				{ K::kNum5, "5" }, { K::kNum6, "6" },
				{ K::kNum7, "7" }, { K::kNum8, "8" },
				{ K::kNum9, "9" }, { K::kNum0, "0" },
				{ K::kMinus, "Minus (-)" }, { K::kEquals, "Equals (=)" },
				{ K::kBracketLeft, "Bracket Left ([)" },
				{ K::kBracketRight, "Bracket Right (])" },
				{ K::kSemicolon, "Semicolon (;)" },
				{ K::kApostrophe, "Apostrophe (')" },
				{ K::kTilde, "Tilde (~)" },
				{ K::kBackslash, "Backslash" },
				{ K::kComma, "Comma (,)" }, { K::kPeriod, "Period (.)" },
				{ K::kSlash, "Slash (/)" },
				{ K::kF1, "F1" }, { K::kF2, "F2" }, { K::kF3, "F3" },
				{ K::kF4, "F4" }, { K::kF5, "F5" }, { K::kF6, "F6" },
				{ K::kF7, "F7" }, { K::kF8, "F8" }, { K::kF9, "F9" },
				{ K::kF10, "F10" }, { K::kF11, "F11" },
				{ K::kF12, "F12" },
				{ K::kEscape, "Escape" }, { K::kTab, "Tab" },
				{ K::kCapsLock, "Caps Lock" },
				{ K::kLeftShift, "Shift (Left)" },
				{ K::kRightShift, "Shift (Right)" },
				{ K::kLeftControl, "Ctrl (Left)" },
				{ K::kRightControl, "Ctrl (Right)" },
				{ K::kLeftAlt, "Alt (Left)" },
				{ K::kRightAlt, "Alt (Right)" },
				{ K::kSpacebar, "Space" }, { K::kEnter, "Enter" },
				{ K::kBackspace, "Backspace" },
				{ K::kPrintScreen, "Print Screen" },
				{ K::kScrollLock, "Scroll Lock" }, { K::kPause, "Pause" },
				{ K::kNumLock, "Num Lock" },
				{ K::kUp, "Up Arrow" }, { K::kDown, "Down Arrow" },
				{ K::kLeft, "Left Arrow" }, { K::kRight, "Right Arrow" },
				{ K::kInsert, "Insert" }, { K::kDelete, "Delete" },
				{ K::kHome, "Home" }, { K::kEnd, "End" },
				{ K::kPageUp, "Page Up" }, { K::kPageDown, "Page Down" },
				{ K::kKP_0, "Num 0" }, { K::kKP_1, "Num 1" },
				{ K::kKP_2, "Num 2" }, { K::kKP_3, "Num 3" },
				{ K::kKP_4, "Num 4" }, { K::kKP_5, "Num 5" },
				{ K::kKP_6, "Num 6" }, { K::kKP_7, "Num 7" },
				{ K::kKP_8, "Num 8" }, { K::kKP_9, "Num 9" },
				{ K::kKP_Plus, "Num +" }, { K::kKP_Subtract, "Num -" },
				{ K::kKP_Multiply, "Num *" },
				{ K::kKP_Divide, "Num /" },
				{ K::kKP_Enter, "Num Enter" },
				{ K::kKP_Decimal, "Num Dot" }
			};
			return keys;
		}

		const std::vector<KeyOption>& GamepadKeys()
		{
			using K = RE::BSWin32GamepadDevice::Keys;
			static const std::vector<KeyOption> keys{
				{ 0, "None" },
				{ K::kUp + kGamepadOffset, "D-Pad Up" },
				{ K::kDown + kGamepadOffset, "D-Pad Down" },
				{ K::kLeft + kGamepadOffset, "D-Pad Left" },
				{ K::kRight + kGamepadOffset, "D-Pad Right" },
				{ K::kStart + kGamepadOffset, "Start / Options" },
				{ K::kBack + kGamepadOffset, "Back / Share / Select" },
				{ K::kLeftThumb + kGamepadOffset, "LS / L3" },
				{ K::kRightThumb + kGamepadOffset, "RS / R3" },
				{ K::kLeftShoulder + kGamepadOffset, "LB / L1" },
				{ K::kRightShoulder + kGamepadOffset, "RB / R1" },
				{ K::kLeftTrigger + kGamepadOffset, "LT / L2" },
				{ K::kRightTrigger + kGamepadOffset, "RT / R2" },
				{ K::kA + kGamepadOffset, "A / Cross" },
				{ K::kB + kGamepadOffset, "B / Circle" },
				{ K::kX + kGamepadOffset, "X / Square" },
				{ K::kY + kGamepadOffset, "Y / Triangle" }
			};
			return keys;
		}

		std::string ToLower(std::string a_text)
		{
			std::ranges::transform(a_text, a_text.begin(), [](unsigned char a_char) {
				return static_cast<char>(std::tolower(a_char));
			});
			return a_text;
		}

		const char* DirectionName(std::uint32_t a_id)
		{
			switch (a_id) {
			case InputManagerAPI::VKEY_DIR_UP:
				return GetLoc("direction.up", "Up");
			case InputManagerAPI::VKEY_DIR_DOWN:
				return GetLoc("direction.down", "Down");
			case InputManagerAPI::VKEY_DIR_LEFT:
				return GetLoc("direction.left", "Left");
			case InputManagerAPI::VKEY_DIR_RIGHT:
				return GetLoc("direction.right", "Right");
			case InputManagerAPI::VKEY_DIR_UPRIGHT:
				return GetLoc("direction.up_right", "Up-Right");
			case InputManagerAPI::VKEY_DIR_UPLEFT:
				return GetLoc("direction.up_left", "Up-Left");
			case InputManagerAPI::VKEY_DIR_DOWNRIGHT:
				return GetLoc("direction.down_right", "Down-Right");
			case InputManagerAPI::VKEY_DIR_DOWNLEFT:
				return GetLoc("direction.down_left", "Down-Left");
			default:
				return nullptr;
			}
		}

		const char* KeyName(
			std::uint32_t a_id,
			const std::vector<KeyOption>& a_options)
		{
			if (const auto direction = DirectionName(a_id)) {
				return direction;
			}
			const auto found = std::ranges::find(
				a_options,
				a_id,
				&KeyOption::id);
			return found != a_options.end() ?
				found->name :
				GetLoc("common.unknown", "Unknown");
		}

		const char* ActionStateName(int a_action)
		{
			switch (a_action) {
			case 0:
				return GetLoc("action.ignore", "Ignore");
			case 1:
				return GetLoc("action.tap", "Tap");
			case 2:
				return GetLoc("action.hold", "Hold");
			case 3:
				return GetLoc("action.gesture", "Gesture");
			case 4:
				return GetLoc("action.press", "Press");
			default:
				return GetLoc("common.unknown", "Unknown");
			}
		}

		std::string FormatAction(int a_action, int a_tapCount)
		{
			std::string result = ActionStateName(a_action);
			if (a_action == 1) {
				result += " x" + std::to_string(std::max(a_tapCount, 1));
			}
			return result;
		}

		bool SearchableKeyCombo(
			const char* a_label,
			std::uint32_t& a_current,
			const std::vector<KeyOption>& a_options)
		{
			bool changed = false;
			const auto preview = KeyName(a_current, a_options);
			if (ImGui::BeginCombo(a_label, preview)) {
				static std::unordered_map<std::string, std::string> searches;
				auto& search = searches[a_label];
				char buffer[128]{};
				strcpy_s(buffer, search.c_str());
				if (ImGui::IsWindowAppearing()) {
					buffer[0] = '\0';
					search.clear();
					ImGui::SetKeyboardFocusHere();
				}
				if (ImGui::InputText(
						(GetLoc("common.filter", "Filter...") +
						 std::string("##") + a_label)
							.c_str(),
						buffer,
						sizeof(buffer))) {
					search = buffer;
				}
				ImGui::Separator();

				const auto loweredSearch = ToLower(search);
				for (const auto& option : a_options) {
					if (!loweredSearch.empty() &&
						ToLower(option.name).find(loweredSearch) ==
							std::string::npos) {
						continue;
					}

					const bool selected = option.id == a_current;
					if (ImGui::Selectable(option.name, selected)) {
						a_current = option.id;
						changed = true;
					}
					if (selected) {
						ImGui::SetItemDefaultFocus();
					}
				}
				ImGui::EndCombo();
			}
			return changed;
		}

		void DrawActionCombo(
			const char* a_label,
			int& a_action,
			bool a_isModifier,
			int a_mainAction)
		{
			a_action = std::clamp(a_action, 0, 4);
			if (ImGui::BeginCombo(a_label, ActionStateName(a_action))) {
				for (int index = 0; index < 5; ++index) {
					if (!a_isModifier && index == 3) {
						continue;
					}
					if (a_isModifier &&
						index == 3 &&
						a_mainAction != 2 &&
						a_mainAction != 4) {
						continue;
					}

					const bool selected = index == a_action;
					if (ImGui::Selectable(ActionStateName(index), selected)) {
						a_action = index;
					}
					if (selected) {
						ImGui::SetItemDefaultFocus();
					}
				}
				ImGui::EndCombo();
			}
		}

		void DrawGestureCombo(const char* a_label, std::uint32_t& a_gesture)
		{
			const auto api = InputManagerAPI::API;
			const auto count = api->GetInputCount(2);
			const auto current = static_cast<std::size_t>(a_gesture);
			const char* preview = current < count ?
				api->GetInputName(2, static_cast<int>(current)) :
				GetLoc("common.none", "None");

			if (ImGui::BeginCombo(a_label, preview)) {
				for (std::size_t index = 0; index < count; ++index) {
					const bool selected = index == current;
					const auto name =
						api->GetInputName(2, static_cast<int>(index));
					if (ImGui::Selectable(
							name ? name : GetLoc("common.unnamed", "Unnamed"),
							selected)) {
						a_gesture = static_cast<std::uint32_t>(index);
					}
					if (selected) {
						ImGui::SetItemDefaultFocus();
					}
				}
				ImGui::EndCombo();
			}
		}

		void DrawStickCombo(const char* a_label, int& a_stick)
		{
			const char* sticks[]{
				GetLoc("menu.left_stick", "Left Stick"),
				GetLoc("menu.right_stick", "Right Stick")
			};
			a_stick = std::clamp(a_stick, 0, 1);
			if (ImGui::BeginCombo(a_label, sticks[a_stick])) {
				for (int index = 0; index < 2; ++index) {
					const bool selected = index == a_stick;
					if (ImGui::Selectable(sticks[index], selected)) {
						a_stick = index;
					}
					if (selected) {
						ImGui::SetItemDefaultFocus();
					}
				}
				ImGui::EndCombo();
			}
		}

		void DrawActionEditor(
			const char* a_popupID,
			int& a_editingID,
			InputManagerAPI::ActionInfo& a_staging,
			bool& a_showError)
		{
			if (!ImGui::BeginPopup(a_popupID)) {
				return;
			}

			if (a_editingID >= 0 && a_staging.isValid) {
				ImGui::TextColored(
					{ 0.4F, 1.0F, 0.4F, 1.0F },
					"%s: %s",
					GetLoc("menu.editing_action", "Editing Action"),
					a_staging.name ?
						a_staging.name :
						GetLoc("common.unnamed", "Unnamed"));
				ImGui::Separator();

				ImGui::TextColored(
					{ 0.7F, 0.7F, 1.0F, 1.0F },
					"%s",
					GetLoc("menu.pc_settings", "PC Settings"));
				SearchableKeyCombo(
					GetLoc("menu.pc_main_key", "PC Main Key"),
					a_staging.pcMainKey,
					PCKeys());
				DrawActionCombo(
					GetLoc("menu.pc_main_action", "PC Main Action"),
					a_staging.pcMainAction,
					false,
					a_staging.pcMainAction);
				if (a_staging.pcMainAction == 1) {
					ImGui::InputInt(
						GetLoc("menu.pc_main_taps", "PC Main Taps"),
						&a_staging.pcMainTapCount);
				}

				if (a_staging.pcModAction == 3 &&
					a_staging.pcMainAction != 2 &&
					a_staging.pcMainAction != 4) {
					a_staging.pcModAction = 0;
				}
				DrawActionCombo(
					GetLoc("menu.pc_modifier_action", "PC Modifier Action"),
					a_staging.pcModAction,
					true,
					a_staging.pcMainAction);
				if (a_staging.pcModAction == 3) {
					DrawGestureCombo(
						GetLoc("menu.pc_gesture", "PC Gesture"),
						a_staging.pcModifierKey);
				} else {
					SearchableKeyCombo(
						GetLoc("menu.pc_modifier_key", "PC Modifier Key"),
						a_staging.pcModifierKey,
						PCKeys());
					if (a_staging.pcModAction == 1) {
						ImGui::InputInt(
							GetLoc("menu.pc_modifier_taps", "PC Modifier Taps"),
							&a_staging.pcModTapCount);
					}
				}

				ImGui::Spacing();
				ImGui::TextColored(
					{ 0.7F, 1.0F, 0.7F, 1.0F },
					"%s",
					GetLoc("menu.gamepad_settings", "Gamepad Settings"));
				SearchableKeyCombo(
					GetLoc("menu.gamepad_main_key", "Gamepad Main Key"),
					a_staging.gamepadMainKey,
					GamepadKeys());
				DrawActionCombo(
					GetLoc("menu.gamepad_main_action", "Gamepad Main Action"),
					a_staging.gamepadMainAction,
					false,
					a_staging.gamepadMainAction);
				if (a_staging.gamepadMainAction == 1) {
					ImGui::InputInt(
						GetLoc("menu.gamepad_main_taps", "Gamepad Main Taps"),
						&a_staging.gamepadMainTapCount);
				}

				if (a_staging.gamepadModAction == 3 &&
					a_staging.gamepadMainAction != 2 &&
					a_staging.gamepadMainAction != 4) {
					a_staging.gamepadModAction = 0;
				}
				DrawActionCombo(
					GetLoc(
						"menu.gamepad_modifier_action",
						"Gamepad Modifier Action"),
					a_staging.gamepadModAction,
					true,
					a_staging.gamepadMainAction);
				if (a_staging.gamepadModAction == 3) {
					DrawGestureCombo(
						GetLoc("menu.gamepad_gesture", "Gamepad Gesture"),
						a_staging.gamepadModifierKey);
					DrawStickCombo(
						GetLoc("menu.gesture_stick", "Gesture Stick"),
						a_staging.gamepadGestureStick);
				} else {
					SearchableKeyCombo(
						GetLoc(
							"menu.gamepad_modifier_key",
							"Gamepad Modifier Key"),
						a_staging.gamepadModifierKey,
						GamepadKeys());
					if (a_staging.gamepadModAction == 1) {
						ImGui::InputInt(
							GetLoc(
								"menu.gamepad_modifier_taps",
								"Gamepad Modifier Taps"),
							&a_staging.gamepadModTapCount);
					}
				}

				ImGui::Separator();
				if (a_showError) {
					ImGui::TextColored(
						{ 1.0F, 0.2F, 0.2F, 1.0F },
						"%s",
						GetLoc(
							"menu.save_error",
							"Conflict detected or invalid input."));
				}

				if (ImGui::Button(
						GetLoc("common.save", "Save"),
						{ 120.0F, 0.0F })) {
					if (InputManagerAPI::API->UpdateActionMapping(
							a_editingID,
							a_staging)) {
						ImGui::CloseCurrentPopup();
						a_editingID = -1;
					} else {
						a_showError = true;
					}
				}
				ImGui::SameLine();
				if (ImGui::Button(
						GetLoc("common.cancel", "Cancel"),
						{ 120.0F, 0.0F })) {
					ImGui::CloseCurrentPopup();
					a_editingID = -1;
				}
			}
			ImGui::EndPopup();
		}

		void DrawInputTooltip(int a_type, int a_id)
		{
			const auto api = InputManagerAPI::API;
			ImGui::BeginTooltip();
			ImGui::TextColored(
				{ 0.4F, 1.0F, 0.4F, 1.0F },
				"%s",
				GetLoc("menu.input_details", "Input Details"));
			ImGui::Separator();

			if (a_type == 0) {
				const auto info = api->GetActionInfo(a_id);
				if (!info.isValid) {
					ImGui::TextDisabled(
						"%s",
						GetLoc("menu.no_information", "No information available."));
					ImGui::EndTooltip();
					return;
				}

				ImGui::Text(
					"%s: %d | %s: %s",
					GetLoc("common.id", "ID"),
					info.id,
					GetLoc("common.name", "Name"),
					info.name ? info.name : GetLoc("common.unnamed", "Unnamed"));
				ImGui::Text(
					"%s: %s (%s)",
					GetLoc("menu.pc_main_key", "PC Main Key"),
					KeyName(info.pcMainKey, PCKeys()),
					FormatAction(info.pcMainAction, info.pcMainTapCount).c_str());
				if (info.pcModifierKey != 0) {
					const auto modifierName = info.pcModAction == 3 ?
						api->GetInputName(2, static_cast<int>(info.pcModifierKey)) :
						KeyName(info.pcModifierKey, PCKeys());
					ImGui::Text(
						"%s: %s (%s)",
						GetLoc("menu.pc_modifier_key", "PC Modifier Key"),
						modifierName ?
							modifierName :
							GetLoc("common.unnamed", "Unnamed"),
						FormatAction(info.pcModAction, info.pcModTapCount).c_str());
				}
				ImGui::Text(
					"%s: %s (%s)",
					GetLoc("menu.gamepad_main_key", "Gamepad Main Key"),
					KeyName(info.gamepadMainKey, GamepadKeys()),
					FormatAction(
						info.gamepadMainAction,
						info.gamepadMainTapCount)
						.c_str());
				if (info.gamepadModifierKey != 0) {
					const auto modifierName = info.gamepadModAction == 3 ?
						api->GetInputName(
							2,
							static_cast<int>(info.gamepadModifierKey)) :
						KeyName(info.gamepadModifierKey, GamepadKeys());
					ImGui::Text(
						"%s: %s (%s)",
						GetLoc(
							"menu.gamepad_modifier_key",
							"Gamepad Modifier Key"),
						modifierName ?
							modifierName :
							GetLoc("common.unnamed", "Unnamed"),
						FormatAction(
							info.gamepadModAction,
							info.gamepadModTapCount)
							.c_str());
				}
				if (info.useCustomTimings) {
					ImGui::Text(
						"%s: %.2fs | %s: %.2fs",
						GetLoc("menu.tap_window", "Tap Window"),
						info.tapWindow,
						GetLoc("action.hold", "Hold"),
						info.holdDuration);
				}
			} else {
				const auto info = api->GetMotionInfo(a_id);
				if (!info.isValid) {
					ImGui::TextDisabled(
						"%s",
						GetLoc("menu.no_information", "No information available."));
					ImGui::EndTooltip();
					return;
				}

				ImGui::Text(
					"%s: %d | %s: %s",
					GetLoc("common.id", "ID"),
					info.id,
					GetLoc("common.name", "Name"),
					info.name ? info.name : GetLoc("common.unnamed", "Unnamed"));
				ImGui::Text(
					"%s: %.2fs",
					GetLoc("menu.time_window", "Time Window"),
					info.timeWindow);
				std::string pcSequence;
				for (int index = 0; index < info.pcSequenceLength; ++index) {
					if (!pcSequence.empty()) {
						pcSequence += ", ";
					}
					pcSequence += KeyName(info.pcSequence[index], PCKeys());
				}
				std::string gamepadSequence;
				for (int index = 0; index < info.padSequenceLength; ++index) {
					if (!gamepadSequence.empty()) {
						gamepadSequence += ", ";
					}
					gamepadSequence +=
						KeyName(info.padSequence[index], GamepadKeys());
				}
				ImGui::Text(
					"%s: [%s]",
					GetLoc("menu.pc_sequence", "PC Sequence"),
					pcSequence.c_str());
				ImGui::Text(
					"%s: [%s]",
					GetLoc("menu.gamepad_sequence", "Gamepad Sequence"),
					gamepadSequence.c_str());
			}
			ImGui::EndTooltip();
		}

		void EditInputs(const InputDescriptor& a_descriptor)
		{
			const auto api = InputManagerAPI::API;
			if (!api) {
				ImGui::TextDisabled(
					"%s",
					GetLoc("menu.input_manager_missing", "Input Manager not found."));
				return;
			}

			ImGui::PushID(a_descriptor.actionID);
			bool changed = false;
			static int editingActionID = -1;
			static InputManagerAPI::ActionInfo staging{};
			static bool showEditError = false;
			constexpr const char* editPopupID = "EditAction";
			bool openEditPopup = false;
			auto& selectedActions = InputSettings::Actions(a_descriptor.slot);
			auto& selectedMotions = InputSettings::Motions(a_descriptor.slot);

			auto drawSelected = [&](std::vector<int>& a_list, int a_type) {
				for (std::size_t index = 0; index < a_list.size();) {
					ImGui::PushID(
						("Selected_" + std::to_string(a_type) + "_" +
						 std::to_string(index))
							.c_str());
					const auto name = api->GetInputName(a_type, a_list[index]);
					ImGui::Text(
						"[%s] [%d] %s",
						a_type == 0 ?
							GetLoc("common.action", "Action") :
							GetLoc("common.motion", "Motion"),
						a_list[index],
						name ? name : GetLoc("common.unnamed", "Unnamed"));

					if (a_type == 0) {
						ImGui::SameLine();
						if (ImGui::Button(GetLoc("common.edit", "Edit"))) {
							editingActionID = a_list[index];
							staging = api->GetActionInfo(editingActionID);
							showEditError = false;
							openEditPopup = true;
						}
					}

					ImGui::SameLine();
					if (ImGui::Button(GetLoc("common.remove", "Remove"))) {
						api->UpdateListener(
							a_type,
							a_list[index],
							kModName,
							GetLoc(
								a_descriptor.locKey,
								a_descriptor.fallbackLabel),
							false);
						a_list.erase(a_list.begin() + index);
						changed = true;
						ImGui::PopID();
						continue;
					}
					ImGui::PopID();
					++index;
				}
			};

			drawSelected(selectedActions, 0);
			if (a_descriptor.acceptsMotion) {
				drawSelected(selectedMotions, 1);
			}
			if (openEditPopup) {
				ImGui::OpenPopup(editPopupID);
			}
			DrawActionEditor(
				editPopupID,
				editingActionID,
				staging,
				showEditError);

			if (ImGui::Button(GetLoc("menu.add_input", "+ Add Input"))) {
				ImGui::OpenPopup("AddInput");
			}

			if (ImGui::BeginPopup("AddInput")) {
				static char searchBuffer[128]{};
				if (ImGui::IsWindowAppearing()) {
					searchBuffer[0] = '\0';
					ImGui::SetKeyboardFocusHere();
				}

				if (ImGui::BeginTabBar("InputTabs")) {
					int selectedType = -1;
					if (ImGui::BeginTabItem(GetLoc("common.actions", "Actions"))) {
						selectedType = 0;
						ImGui::EndTabItem();
					}
					if (a_descriptor.acceptsMotion &&
						ImGui::BeginTabItem(GetLoc("common.motions", "Motions"))) {
						selectedType = 1;
						ImGui::EndTabItem();
					}

					if (selectedType >= 0) {
						ImGui::InputText(
							GetLoc("common.filter", "Filter..."),
							searchBuffer,
							sizeof(searchBuffer));
						ImGui::Separator();
						const auto search = ToLower(searchBuffer);
						ImGui::BeginChild(
							"InputList",
							{ 340.0F, 230.0F },
							true);
						const auto count = api->GetInputCount(selectedType);
						for (std::size_t index = 0; index < count; ++index) {
							const auto id = static_cast<int>(index);
							const auto name = api->GetInputName(selectedType, id);
							const auto label =
								"[" + std::to_string(id) + "] " +
								(name ? name : GetLoc("common.unnamed", "Unnamed"));
							if (!search.empty() &&
								ToLower(label).find(search) == std::string::npos) {
								continue;
							}

							if (ImGui::Selectable(label.c_str(), false)) {
								auto& destination = selectedType == 0 ?
									selectedActions :
									selectedMotions;
								if (std::ranges::find(destination, id) ==
									destination.end()) {
									destination.push_back(id);
									changed = true;
								}
								ImGui::CloseCurrentPopup();
							}
							if (ImGui::IsItemHovered()) {
								DrawInputTooltip(selectedType, id);
							}
						}
						ImGui::EndChild();
					}
					ImGui::EndTabBar();
				}
				ImGui::EndPopup();
			}

			if (changed) {
				RegisterAllInputs();
				SaveSettings();
				RegisterTweenPauseControl();
				InputManagerListener::GetSingleton().Reset();
			}
			ImGui::PopID();
		}

		bool LoadJSON(rapidjson::Document& a_document)
		{
			std::ifstream file(kSettingsPath, std::ios::binary);
			if (!file.is_open()) {
				return false;
			}
			std::stringstream stream;
			stream << file.rdbuf();
			const auto content = stream.str();
			a_document.Parse(content.c_str());
			return !a_document.HasParseError() && a_document.IsObject();
		}

		void ReadIDs(
			const rapidjson::Value& a_document,
			const char* a_name,
			std::vector<int>& a_values)
		{
			if (!a_document.HasMember(a_name) ||
				!a_document[a_name].IsArray()) {
				return;
			}
			a_values.clear();
			for (const auto& value : a_document[a_name].GetArray()) {
				if (value.IsInt()) {
					a_values.push_back(value.GetInt());
				}
			}
		}

		void WriteIDs(
			rapidjson::Document& a_document,
			const char* a_name,
			const std::vector<int>& a_values)
		{
			auto& allocator = a_document.GetAllocator();
			rapidjson::Value array(rapidjson::kArrayType);
			for (const auto value : a_values) {
				array.PushBack(value, allocator);
			}
			rapidjson::Value name;
			name.SetString(a_name, allocator);
			a_document.AddMember(name, array, allocator);
		}

		bool EqualsIgnoreCase(std::string_view a_left, std::string_view a_right)
		{
			return a_left.size() == a_right.size() &&
			       std::ranges::equal(
					   a_left,
					   a_right,
					   [](unsigned char a, unsigned char b) {
						   return std::tolower(a) == std::tolower(b);
					   });
		}

		bool IsWheelBinding(const InputDescriptor& a_descriptor)
		{
			return a_descriptor.pcMainKey ==
					       RE::BSWin32MouseDevice::Keys::kWheelUp +
						       kMouseOffset ||
			       a_descriptor.pcMainKey ==
					       RE::BSWin32MouseDevice::Keys::kWheelDown +
						       kMouseOffset;
		}

		int ScorePlatformMapping(
			std::uint32_t a_expectedMainKey,
			std::uint32_t a_expectedModifierKey,
			std::uint32_t a_actualMainKey,
			int a_actualMainAction,
			std::uint32_t a_actualModifierKey,
			int a_actualModifierAction,
			bool a_requirePress)
		{
			if (a_expectedMainKey == 0) {
				return a_actualMainKey == 0 ? 0 : -1;
			}
			if (a_actualMainKey == 0) {
				return 0;
			}

			bool canonical =
				a_actualMainKey == a_expectedMainKey &&
				a_actualModifierKey == a_expectedModifierKey;
			const bool reversed =
				a_expectedModifierKey != 0 &&
				a_actualMainKey == a_expectedModifierKey &&
				a_actualModifierKey == a_expectedMainKey;
			if (!canonical && !reversed) {
				return -1;
			}

			if (a_requirePress) {
				if (a_actualMainAction != kPress) {
					return -1;
				}
			} else if (
				a_actualMainAction != kHold &&
				a_actualMainAction != kPress) {
				return -1;
			}

			if (a_expectedModifierKey != 0 &&
				a_actualModifierAction != kHold &&
				a_actualModifierAction != kPress) {
				return -1;
			}

			int score = canonical ? 100 : 80;
			score += a_actualMainAction == kHold ? 30 : 10;
			if (a_expectedModifierKey != 0) {
				score += a_actualModifierAction == kHold ? 15 : 5;
			}
			return score;
		}

		int ScoreAction(
			const InputDescriptor& a_descriptor,
			const InputManagerAPI::ActionInfo& a_info)
		{
			if (!a_info.isValid) {
				return -1;
			}

			const auto pcScore = ScorePlatformMapping(
				a_descriptor.pcMainKey,
				a_descriptor.pcModifierKey,
				a_info.pcMainKey,
				a_info.pcMainAction,
				a_info.pcModifierKey,
				a_info.pcModAction,
				IsWheelBinding(a_descriptor));
			const auto gamepadScore = ScorePlatformMapping(
				a_descriptor.gamepadMainKey,
				a_descriptor.gamepadModifierKey,
				a_info.gamepadMainKey,
				a_info.gamepadMainAction,
				a_info.gamepadModifierKey,
				a_info.gamepadModAction,
				false);
			if (pcScore < 0 || gamepadScore < 0) {
				return -1;
			}

			const bool hasDefaultMapping =
				a_descriptor.pcMainKey != 0 ||
				a_descriptor.gamepadMainKey != 0;
			if (hasDefaultMapping && pcScore == 0 && gamepadScore == 0) {
				return -1;
			}

			auto score = pcScore + gamepadScore;
			if (pcScore > 0 && gamepadScore > 0) {
				score += 50;
			}
			if (a_info.name &&
				EqualsIgnoreCase(a_info.name, a_descriptor.fallbackLabel)) {
				score += 20;
			}
			return score;
		}

		int FindCompatibleAction(const InputDescriptor& a_descriptor)
		{
			const auto api = InputManagerAPI::API;
			const auto count = api->GetInputCount(0);
			const bool hasDefaultMapping =
				a_descriptor.pcMainKey != 0 ||
				a_descriptor.gamepadMainKey != 0;
			int bestID = -1;
			int bestScore = -1;

			for (std::size_t index = 0; index < count; ++index) {
				const auto id = static_cast<int>(index);
				const auto info = api->GetActionInfo(id);
				auto score = ScoreAction(a_descriptor, info);

				if (!hasDefaultMapping) {
					score =
						info.isValid &&
								info.name &&
								EqualsIgnoreCase(
									info.name,
									a_descriptor.fallbackLabel) ?
							1 :
							-1;
				}
				if (score > bestScore) {
					bestScore = score;
					bestID = id;
				}
			}
			return bestID;
		}

		bool HasValidSelectedAction(const InputDescriptor& a_descriptor)
		{
			const auto api = InputManagerAPI::API;
			const auto count = api->GetInputCount(0);
			return std::ranges::any_of(
				InputSettings::Actions(a_descriptor.slot),
				[&](int a_id) {
					return a_id >= 0 &&
					       static_cast<std::size_t>(a_id) < count &&
					       api->GetActionInfo(a_id).isValid;
				});
		}

		bool HasCustomSelectedAction(const InputDescriptor& a_descriptor)
		{
			const auto api = InputManagerAPI::API;
			const auto count = api->GetInputCount(0);
			return std::ranges::any_of(
				InputSettings::Actions(a_descriptor.slot),
				[&](int a_id) {
					if (a_id < 0 ||
						static_cast<std::size_t>(a_id) >= count) {
						return false;
					}
					const auto info = api->GetActionInfo(a_id);
					return info.isValid &&
					       info.name &&
					       !EqualsIgnoreCase(
							   info.name,
							   a_descriptor.fallbackLabel);
				});
		}

		std::string SettingsMember(
			const InputDescriptor& a_descriptor,
			std::string_view a_suffix)
		{
			return std::string(a_descriptor.jsonBase) + std::string(a_suffix);
		}

		void UpdateDescriptorListeners(
			const InputDescriptor& a_descriptor,
			bool a_register)
		{
			const auto api = InputManagerAPI::API;
			if (!api) {
				return;
			}
			for (const auto id : InputSettings::Actions(a_descriptor.slot)) {
				api->UpdateListener(
					0,
					id,
					kModName,
					GetLoc(
						a_descriptor.locKey,
						a_descriptor.fallbackLabel),
					a_register);
			}
			if (a_descriptor.acceptsMotion) {
				for (const auto id : InputSettings::Motions(a_descriptor.slot)) {
					api->UpdateListener(
						1,
						id,
						kModName,
						GetLoc(
							a_descriptor.locKey,
							a_descriptor.fallbackLabel),
						a_register);
				}
			}
		}

	}

	const char* GetLoc(const std::string& a_key, const char* a_fallback)
	{
		const auto found = language.find(a_key);
		return found != language.end() ? found->second.c_str() : a_fallback;
	}

	void LoadLanguage()
	{
		language.clear();
		std::ifstream file(kLanguagePath, std::ios::binary);
		if (!file.is_open()) {
			logger::info("Cinematic Camera Language.json not found; using defaults");
			return;
		}

		std::stringstream stream;
		stream << file.rdbuf();
		auto content = stream.str();
		if (content.size() >= 3 &&
			static_cast<unsigned char>(content[0]) == 0xEF &&
			static_cast<unsigned char>(content[1]) == 0xBB &&
			static_cast<unsigned char>(content[2]) == 0xBF) {
			content.erase(0, 3);
		}

		rapidjson::Document document;
		document.Parse(content.c_str());
		if (document.HasParseError() || !document.IsObject()) {
			logger::warn("Cinematic Camera Language.json is invalid");
			return;
		}

		for (auto member = document.MemberBegin();
			 member != document.MemberEnd();
			 ++member) {
			if (member->value.IsString()) {
				language[member->name.GetString()] = member->value.GetString();
			} else if (member->value.IsObject()) {
				const std::string category = member->name.GetString();
				for (auto child = member->value.MemberBegin();
					 child != member->value.MemberEnd();
					 ++child) {
					if (child->value.IsString()) {
						language[category + "." + child->name.GetString()] =
							child->value.GetString();
					}
				}
			}
		}
	}

	void LoadSettings()
	{
		if (settingsLoaded) {
			return;
		}
		settingsLoaded = true;

		rapidjson::Document document;
		if (!LoadJSON(document)) {
			return;
		}
		for (const auto& descriptor : kInputs) {
			const auto actionName = SettingsMember(descriptor, "ActionIDs");
			const auto motionName = SettingsMember(descriptor, "MotionIDs");
			ReadIDs(
				document,
				actionName.c_str(),
				InputSettings::Actions(descriptor.slot));
			ReadIDs(
				document,
				motionName.c_str(),
				InputSettings::Motions(descriptor.slot));
		}
		if (document.HasMember("DefaultInputSchemaVersion") &&
			document["DefaultInputSchemaVersion"].IsUint()) {
			InputSettings::defaultInputSchemaVersion =
				document["DefaultInputSchemaVersion"].GetUint();
		} else if (
			document.HasMember("DefaultInputsInitialized") &&
			document["DefaultInputsInitialized"].IsBool() &&
			document["DefaultInputsInitialized"].GetBool()) {
			// Settings written by the first multi-binding implementation.
			InputSettings::defaultInputSchemaVersion = 1;
		}
		if (document.HasMember("MoveCameraOnFreeze") &&
			document["MoveCameraOnFreeze"].IsBool()) {
			MovementSettings::moveOnFreeze =
				document["MoveCameraOnFreeze"].GetBool();
		}
		if (document.HasMember("MoveCameraOnRelease") &&
			document["MoveCameraOnRelease"].IsBool()) {
			MovementSettings::moveOnRelease =
				document["MoveCameraOnRelease"].GetBool();
		}
		if (document.HasMember("MoveCameraOnFollow") &&
			document["MoveCameraOnFollow"].IsBool()) {
			MovementSettings::moveOnFollow =
				document["MoveCameraOnFollow"].GetBool();
		}
		if (document.HasMember("FollowYawSpeed") &&
			document["FollowYawSpeed"].IsNumber()) {
			FollowSettings::yawSpeed =
				document["FollowYawSpeed"].GetFloat();
		}
		if (document.HasMember("FollowPitchSpeed") &&
			document["FollowPitchSpeed"].IsNumber()) {
			FollowSettings::pitchSpeed =
				document["FollowPitchSpeed"].GetFloat();
		}
		if (document.HasMember("FollowTargetHeightOffset") &&
			document["FollowTargetHeightOffset"].IsNumber()) {
			FollowSettings::targetHeightOffset =
				document["FollowTargetHeightOffset"].GetFloat();
		}
		FollowSettings::yawSpeed =
			std::clamp(FollowSettings::yawSpeed, 0.1F, 20.0F);
		FollowSettings::pitchSpeed =
			std::clamp(FollowSettings::pitchSpeed, 0.1F, 20.0F);
		FollowSettings::targetHeightOffset =
			std::clamp(FollowSettings::targetHeightOffset, -200.0F, 200.0F);
	}

	void SaveSettings()
	{
		std::error_code error;
		std::filesystem::create_directories(kModDirectory, error);
		if (error) {
			logger::error(
				"Could not create Cinematic Camera settings directory: {}",
				error.message());
			return;
		}

		rapidjson::Document document;
		document.SetObject();
		for (const auto& descriptor : kInputs) {
			const auto actionName = SettingsMember(descriptor, "ActionIDs");
			const auto motionName = SettingsMember(descriptor, "MotionIDs");
			WriteIDs(
				document,
				actionName.c_str(),
				InputSettings::Actions(descriptor.slot));
			WriteIDs(
				document,
				motionName.c_str(),
				InputSettings::Motions(descriptor.slot));
		}
		document.AddMember(
			"DefaultInputSchemaVersion",
			InputSettings::defaultInputSchemaVersion,
			document.GetAllocator());
		document.AddMember(
			"MoveCameraOnFreeze",
			MovementSettings::moveOnFreeze,
			document.GetAllocator());
		document.AddMember(
			"MoveCameraOnRelease",
			MovementSettings::moveOnRelease,
			document.GetAllocator());
		document.AddMember(
			"MoveCameraOnFollow",
			MovementSettings::moveOnFollow,
			document.GetAllocator());
		document.AddMember(
			"FollowYawSpeed",
			FollowSettings::yawSpeed,
			document.GetAllocator());
		document.AddMember(
			"FollowPitchSpeed",
			FollowSettings::pitchSpeed,
			document.GetAllocator());
		document.AddMember(
			"FollowTargetHeightOffset",
			FollowSettings::targetHeightOffset,
			document.GetAllocator());

		rapidjson::StringBuffer buffer;
		rapidjson::PrettyWriter<rapidjson::StringBuffer> writer(buffer);
		document.Accept(writer);

		std::ofstream file(kSettingsPath, std::ios::binary | std::ios::trunc);
		if (!file.is_open()) {
			logger::error("Could not save {}", kSettingsPath);
			return;
		}
		file.write(buffer.GetString(), static_cast<std::streamsize>(buffer.GetSize()));
	}

	void EnsureDefaultInputs()
	{
		const auto api = InputManagerAPI::API;
		if (!api) {
			return;
		}
		LoadSettings();
		if (InputSettings::defaultInputSchemaVersion >=
			kInputSchemaVersion) {
			return;
		}

		std::array<bool, InputSettings::kInputSlotCount> needsCreation{};
		// Resolve the complete list against the Actions that existed when the
		// API became ready. No Action is created during this discovery pass.
		for (const auto& descriptor : kInputs) {
			if (HasCustomSelectedAction(descriptor)) {
				continue;
			}

			auto& actions = InputSettings::Actions(descriptor.slot);
			const auto compatibleAction = FindCompatibleAction(descriptor);
			if (compatibleAction >= 0) {
				actions.clear();
				actions.push_back(compatibleAction);
				const auto info = api->GetActionInfo(compatibleAction);
				logger::info(
					"Existing Input Manager action '{}' reused for '{}'",
					info.name ? info.name : "Unnamed",
					descriptor.fallbackLabel);
				continue;
			}

			if (HasValidSelectedAction(descriptor)) {
				// Keep a valid named default that the user edited into a custom
				// mapping instead of replacing their choice during migration.
				continue;
			}

			actions.clear();
			needsCreation[static_cast<std::size_t>(descriptor.slot)] = true;
		}

		bool allReady = true;
		for (const auto& descriptor : kInputs) {
			if (!needsCreation[
					static_cast<std::size_t>(descriptor.slot)]) {
				continue;
			}

			auto& actions = InputSettings::Actions(descriptor.slot);
			const auto actionID =
				api->CreateInput(0, descriptor.fallbackLabel);
			if (actionID < 0) {
				allReady = false;
				logger::error(
					"Could not create default Input Manager action '{}'",
					descriptor.fallbackLabel);
				continue;
			}

			const bool hasDefaultMapping =
				descriptor.pcMainKey != 0 ||
				descriptor.gamepadMainKey != 0;
			auto mapping = api->GetActionInfo(actionID);
			if (!mapping.isValid) {
				api->DeleteInput(0, actionID);
				allReady = false;
				logger::error(
					"Default action '{}' returned an invalid mapping",
					descriptor.fallbackLabel);
				continue;
			}
			if (hasDefaultMapping) {

				mapping.pcMainKey = descriptor.pcMainKey;
				mapping.pcMainAction =
					descriptor.pcMainKey != 0 ?
						(IsWheelBinding(descriptor) ? kPress : kHold) :
						0;
				mapping.pcMainTapCount = 1;
				mapping.pcModifierKey = descriptor.pcModifierKey;
				mapping.pcModAction =
					descriptor.pcModifierKey != 0 ? kHold : 0;
				mapping.pcModTapCount = 1;
				mapping.gamepadMainKey = descriptor.gamepadMainKey;
				mapping.gamepadMainAction =
					descriptor.gamepadMainKey != 0 ? kHold : 0;
				mapping.gamepadMainTapCount = 1;
				mapping.gamepadModifierKey =
					descriptor.gamepadModifierKey;
				mapping.gamepadModAction =
					descriptor.gamepadModifierKey != 0 ? kHold : 0;
				mapping.gamepadModTapCount = 1;
				if (!api->UpdateActionMapping(actionID, mapping)) {
					api->DeleteInput(0, actionID);
					allReady = false;
					logger::error(
						"Could not configure default action '{}'",
						descriptor.fallbackLabel);
					continue;
				}
			}

			actions.push_back(actionID);
			logger::info(
				"Default Input Manager action '{}' created",
				descriptor.fallbackLabel);
		}

		if (allReady) {
			InputSettings::defaultInputSchemaVersion =
				kInputSchemaVersion;
		}
		SaveSettings();
	}

	void RegisterAllInputs()
	{
		const auto api = InputManagerAPI::API;
		if (!api) {
			return;
		}
		for (const auto& descriptor : kInputs) {
			UpdateDescriptorListeners(descriptor, true);
		}
	}

	void UnregisterAllInputs()
	{
		const auto api = InputManagerAPI::API;
		if (!api) {
			return;
		}
		for (const auto& descriptor : kInputs) {
			UpdateDescriptorListeners(descriptor, false);
		}
	}

	void RegisterTweenPauseControl()
	{
		const auto dispatcher = SKSE::GetModCallbackEventSource();
		if (!dispatcher || !InputManagerAPI::API) {
			return;
		}

		for (const auto& descriptor : kInputs) {
			rapidjson::Document document;
			document.SetObject();
			auto& allocator = document.GetAllocator();
			document.AddMember("tabId", "gameplay", allocator);
			document.AddMember(
				"tabLabel",
				rapidjson::Value(GetLoc("menu.mods", "Mods"), allocator),
				allocator);
			document.AddMember("categoryId", "cinematic_camera", allocator);
			document.AddMember(
				"categoryLabel",
				rapidjson::Value(
					GetLoc("menu.section", "Cinematic Camera"),
					allocator),
				allocator);
			document.AddMember(
				"actionId",
				rapidjson::Value(descriptor.actionID, allocator),
				allocator);
			document.AddMember(
				"actionLabel",
				rapidjson::Value(
					GetLoc(descriptor.locKey, descriptor.fallbackLabel),
					allocator),
				allocator);
			document.AddMember(
				"acceptsMotion",
				descriptor.acceptsMotion,
				allocator);

			rapidjson::Value mappedIDs(rapidjson::kArrayType);
			for (const auto id : InputSettings::Actions(descriptor.slot)) {
				rapidjson::Value binding(rapidjson::kObjectType);
				binding.AddMember("id", id, allocator);
				binding.AddMember("type", "action", allocator);
				mappedIDs.PushBack(binding, allocator);
			}
			if (descriptor.acceptsMotion) {
				for (const auto id : InputSettings::Motions(descriptor.slot)) {
					rapidjson::Value binding(rapidjson::kObjectType);
					binding.AddMember("id", id, allocator);
					binding.AddMember("type", "motion", allocator);
					mappedIDs.PushBack(binding, allocator);
				}
			}
			document.AddMember("mappedIds", mappedIDs, allocator);

			rapidjson::StringBuffer buffer;
			rapidjson::Writer<rapidjson::StringBuffer> writer(buffer);
			document.Accept(writer);
			SKSE::ModCallbackEvent event{
				"TweenPause_RegisterControl",
				RE::BSFixedString(buffer.GetString()),
				0.0F,
				nullptr
			};
			dispatcher->SendEvent(&event);
		}
	}

	void ApplyTweenPauseUpdate(std::string_view a_payload)
	{
		rapidjson::Document document;
		document.Parse(a_payload.data(), a_payload.size());
		if (document.HasParseError() ||
			!document.IsObject() ||
			!document.HasMember("actionId") ||
			!document["actionId"].IsString()) {
			return;
		}

		const std::string_view actionID = document["actionId"].GetString();
		const auto found = std::ranges::find_if(
			kInputs,
			[&](const InputDescriptor& a_descriptor) {
				return actionID == a_descriptor.actionID;
			});
		if (found == kInputs.end()) {
			return;
		}

		UpdateDescriptorListeners(*found, false);
		std::vector<int> actions;
		std::vector<int> motions;
		if (document.HasMember("mappedIds") &&
			document["mappedIds"].IsArray()) {
			for (const auto& binding : document["mappedIds"].GetArray()) {
				if (!binding.IsObject()) {
					continue;
				}
				if (binding.HasMember("actionID") &&
					binding["actionID"].IsInt()) {
					actions.push_back(binding["actionID"].GetInt());
				} else if (
					binding.HasMember("motionID") &&
					binding["motionID"].IsInt()) {
					motions.push_back(binding["motionID"].GetInt());
				} else if (
					binding.HasMember("id") &&
					binding["id"].IsInt() &&
					binding.HasMember("type") &&
					binding["type"].IsString()) {
					const std::string_view type = binding["type"].GetString();
					(type == "motion" ? motions : actions)
						.push_back(binding["id"].GetInt());
				}
			}
		}

		InputSettings::Actions(found->slot) = std::move(actions);
		InputSettings::Motions(found->slot) =
			found->acceptsMotion ? std::move(motions) : std::vector<int>{};
		UpdateDescriptorListeners(*found, true);
		SaveSettings();
	}

	void Render()
	{
		ImGui::Text(
			"%s",
			GetLoc("menu.title", "Cinematic Camera Input Settings"));
		ImGui::Separator();
		ImGui::TextWrapped(
			"%s",
			GetLoc(
				"menu.description",
				"Configure independent Input Manager bindings for camera modes "
				"and movement. Multiple Actions are supported; Motions are "
				"available for camera toggles."));
		ImGui::Spacing();
		bool movementSettingsChanged = false;
		movementSettingsChanged |= ImGui::Checkbox(
			GetLoc("menu.move_on_freeze", "Move Camera on Freeze Cam"),
			&MovementSettings::moveOnFreeze);
		movementSettingsChanged |= ImGui::Checkbox(
			GetLoc("menu.move_on_release", "Move Camera on Release Cam"),
			&MovementSettings::moveOnRelease);
		movementSettingsChanged |= ImGui::Checkbox(
			GetLoc("menu.move_on_follow", "Move Camera on Follow Cam"),
			&MovementSettings::moveOnFollow);
		if (movementSettingsChanged) {
			InputManagerListener::GetSingleton().Reset();
			SaveSettings();
		}
		ImGui::Spacing();
		if (ImGui::CollapsingHeader(
				GetLoc("menu.follow_settings", "Follow Camera Settings"))) {
			ImGui::Indent();
			bool changed = false;
			changed |= ImGui::SliderFloat(
				GetLoc("menu.follow_yaw_speed", "Horizontal Follow Speed"),
				&FollowSettings::yawSpeed,
				0.1F,
				20.0F,
				"%.2f");
			changed |= ImGui::SliderFloat(
				GetLoc("menu.follow_pitch_speed", "Vertical Follow Speed"),
				&FollowSettings::pitchSpeed,
				0.1F,
				20.0F,
				"%.2f");
			changed |= ImGui::SliderFloat(
				GetLoc("menu.follow_height_offset", "Target Height Offset"),
				&FollowSettings::targetHeightOffset,
				-200.0F,
				200.0F,
				"%.1f");
			if (changed) {
				SaveSettings();
			}
			ImGui::Unindent();
		}
		for (const auto& descriptor : kInputs) {
			if (ImGui::CollapsingHeader(
					GetLoc(descriptor.locKey, descriptor.fallbackLabel))) {
				ImGui::Indent();
				EditInputs(descriptor);
				ImGui::Unindent();
			}
		}
	}

	void Register()
	{
		if (menuRegistered ||
			!InputManagerAPI::API ||
			!SKSEMenuFramework::IsInstalled()) {
			return;
		}

		LoadLanguage();
		LoadSettings();
		SKSEMenuFramework::SetSection(
			GetLoc("menu.section", "Cinematic Camera"));
		SKSEMenuFramework::AddSectionItem(
			GetLoc("menu.input_settings", "Input Settings"),
			Render);
		menuRegistered = true;
		logger::info("Cinematic Camera registered in SKSE Menu Framework");
	}
}
