#include "Manager.h"

#include "Settings.h"

namespace CinematicCamera
{
	namespace
	{
		constexpr float kMovementSpeed = 300.0F;
		constexpr float kMaximumDeltaTime = 0.1F;
		constexpr float kMaximumFollowDeltaTime = 0.05F;
		constexpr float kLeftStickDeadzone = 0.2F;
		constexpr float kPi = 3.14159265358979323846F;
		constexpr float kTwoPi = kPi * 2.0F;

		float NormalizeAngle(float a_angle)
		{
			while (a_angle > kPi) {
				a_angle -= kTwoPi;
			}
			while (a_angle < -kPi) {
				a_angle += kTwoPi;
			}
			return a_angle;
		}

		float InterpolateAngle(
			float a_current,
			float a_target,
			float a_deltaTime,
			float a_speed)
		{
			const auto alpha = 1.0F -
				std::exp(-std::max(a_speed, 0.0F) * a_deltaTime);
			return NormalizeAngle(
				a_current +
				NormalizeAngle(a_target - a_current) *
					std::clamp(alpha, 0.0F, 1.0F));
		}

		RE::NiMatrix3 BuildLookAtRotation(
			RE::NiPoint3 a_forward,
			float a_roll)
		{
			if (a_forward.Unitize() == 0.0F) {
				a_forward = { 0.0F, 1.0F, 0.0F };
			}

			auto right = a_forward.Cross({ 0.0F, 0.0F, 1.0F });
			if (right.Unitize() == 0.0F) {
				right = a_forward.Cross({ 0.0F, 1.0F, 0.0F });
				if (right.Unitize() == 0.0F) {
					right = { 1.0F, 0.0F, 0.0F };
				}
			}

			auto up = right.Cross(a_forward);
			if (up.Unitize() == 0.0F) {
				up = { 0.0F, 0.0F, 1.0F };
			}

			const auto cosine = std::cos(a_roll);
			const auto sine = std::sin(a_roll);
			const auto rolledRight = right * cosine + up * sine;
			const auto rolledUp = up * cosine - right * sine;

			RE::NiMatrix3 result;
			result.entry[0][0] = rolledRight.x;
			result.entry[1][0] = rolledRight.y;
			result.entry[2][0] = rolledRight.z;
			result.entry[0][1] = a_forward.x;
			result.entry[1][1] = a_forward.y;
			result.entry[2][1] = a_forward.z;
			result.entry[0][2] = rolledUp.x;
			result.entry[1][2] = rolledUp.y;
			result.entry[2][2] = rolledUp.z;
			return result;
		}

		bool IsPressed(
			const RE::BSWin32KeyboardDevice& a_keyboard,
			RE::BSKeyboardDevice::Key a_key)
		{
			const auto keyCode = static_cast<std::uint32_t>(a_key);
			const auto& keys = a_keyboard.GetRuntimeData().curState;
			return keyCode < std::size(keys) && (keys[keyCode] & 0x80) != 0;
		}
	}

	Manager& Manager::GetSingleton()
	{
		static Manager singleton;
		return singleton;
	}

	bool Manager::Toggle()
	{
		return SetEnabled(!IsEnabled());
	}

	bool Manager::SetEnabled(bool a_enabled)
	{
		if (a_enabled) {
			if (IsEnabled()) {
				return true;
			}
			if (!CaptureCurrentTransform(cameraWorldTransform)) {
				return false;
			}
			mode = Mode::kFrozen;
			lastUpdateTime = std::chrono::steady_clock::now();
		} else {
			if (mode == Mode::kAttached || mode == Mode::kReleased) {
				return true;
			}
			mode = Mode::kAttached;
		}

		appliedSinceEnabled = false;
		logger::info("FreezeCamera {}", a_enabled ? "enabled" : "disabled");
		return true;
	}

	bool Manager::ToggleReleased()
	{
		return SetReleasedEnabled(!IsReleased());
	}

	bool Manager::SetReleasedEnabled(bool a_enabled)
	{
		if (a_enabled == IsReleased()) {
			return true;
		}

		if (a_enabled) {
			if (!CaptureCurrentTransform(cameraWorldTransform)) {
				return false;
			}
			mode = Mode::kReleased;
			lastUpdateTime = std::chrono::steady_clock::now();
		} else {
			mode = Mode::kAttached;
		}

		appliedSinceEnabled = false;
		logger::info("ReleaseCamera {}", a_enabled ? "enabled" : "disabled");
		return true;
	}

	bool Manager::ToggleFollowing()
	{
		return SetFollowingEnabled(!IsFollowing());
	}

	bool Manager::SetFollowingEnabled(bool a_enabled)
	{
		if (a_enabled == IsFollowing()) {
			return true;
		}

		if (a_enabled) {
			if (mode != Mode::kFrozen &&
				!CaptureCurrentTransform(cameraWorldTransform)) {
				return false;
			}
			mode = Mode::kFollowing;
			InitializeFollowingRotation();
			lastUpdateTime = std::chrono::steady_clock::now();
		} else {
			// Follow is an extension of Freeze: disabling it keeps the last
			// cinematic transform frozen instead of returning to vanilla.
			mode = Mode::kFrozen;
			lastUpdateTime = std::chrono::steady_clock::now();
		}

		appliedSinceEnabled = false;
		logger::info("FollowCamera {}", a_enabled ? "enabled" : "disabled");
		return true;
	}

	void Manager::Reset()
	{
		mode = Mode::kAttached;
		appliedSinceEnabled = false;
		cameraWorldTransform = {};
		lastUpdateTime = {};
		forwardPressed = false;
		backPressed = false;
		leftPressed = false;
		rightPressed = false;
		upPressed = false;
		downPressed = false;
		gamepadModifierPressed = false;
		ResetManagedInput();
		leftStickX = 0.0F;
		leftStickY = 0.0F;
		followYaw = 0.0F;
		followPitch = 0.0F;
		followRoll = 0.0F;
	}

	void Manager::ApplyCameraTransform()
	{
		if (mode == Mode::kAttached) {
			return;
		}

		const auto camera = RE::PlayerCamera::GetSingleton();
		if (!camera || !camera->cameraRoot) {
			return;
		}

		auto* root = camera->cameraRoot.get();
		const auto now = std::chrono::steady_clock::now();
		const auto deltaTime = std::clamp(
			std::chrono::duration<float>(now - lastUpdateTime).count(),
			0.0F,
			mode == Mode::kFollowing ?
				kMaximumFollowDeltaTime :
				kMaximumDeltaTime);
		lastUpdateTime = now;

		if (mode == Mode::kReleased) {
			// Vanilla keeps ownership of mouse/right-stick rotation and camera
			// state transitions. Only the independent world position is retained.
			cameraWorldTransform.rotate = root->world.rotate;
			cameraWorldTransform.scale = root->world.scale;
		}

		if (IsMovementEnabledForCurrentMode()) {
			UpdateControlledPosition(deltaTime);
		}
		if (mode == Mode::kFollowing) {
			UpdateFollowingRotation(deltaTime);
		}

		ApplyWorldTransform(*root, cameraWorldTransform);

		if (!appliedSinceEnabled) {
			appliedSinceEnabled = true;
			const auto modeName = mode == Mode::kFrozen ?
				"Frozen" :
				(mode == Mode::kReleased ? "Released" : "Following");
			logger::info(
				"{} camera transform applied at ({:.2f}, {:.2f}, {:.2f})",
				modeName,
				cameraWorldTransform.translate.x,
				cameraWorldTransform.translate.y,
				cameraWorldTransform.translate.z);
		}
	}

	bool Manager::IsEnabled() const noexcept
	{
		return mode == Mode::kFrozen;
	}

	bool Manager::IsReleased() const noexcept
	{
		return mode == Mode::kReleased;
	}

	bool Manager::IsFollowing() const noexcept
	{
		return mode == Mode::kFollowing;
	}

	bool Manager::IsInputManagerAvailable() const noexcept
	{
		return inputManagerAvailable;
	}

	bool Manager::IsKeyboardCameraControlActive() const
	{
		if (!IsCameraControlled() || !IsMovementEnabledForCurrentMode()) {
			return false;
		}

		if (inputManagerAvailable) {
			return HasManagedMovementInput();
		}

		const auto inputManager = RE::BSInputDeviceManager::GetSingleton();
		const auto keyboard = inputManager ? inputManager->GetKeyboard() : nullptr;
		return keyboard &&
		       IsPressed(*keyboard, RE::BSKeyboardDevice::Key::kLeftAlt);
	}

	bool Manager::IsGamepadCameraControlActive() const noexcept
	{
		return IsCameraControlled() &&
		       IsMovementEnabledForCurrentMode() &&
		       (inputManagerAvailable ? HasManagedMovementInput() : gamepadModifierPressed);
	}

	void Manager::SetMovementButtonState(MovementButton a_button, bool a_pressed)
	{
		switch (a_button) {
		case MovementButton::kForward:
			forwardPressed = a_pressed;
			break;
		case MovementButton::kBack:
			backPressed = a_pressed;
			break;
		case MovementButton::kLeft:
			leftPressed = a_pressed;
			break;
		case MovementButton::kRight:
			rightPressed = a_pressed;
			break;
		}
	}

	void Manager::SetVerticalMovementState(bool a_up, bool a_pressed)
	{
		(a_up ? upPressed : downPressed) = a_pressed;
	}

	void Manager::SetGamepadModifierState(bool a_pressed)
	{
		gamepadModifierPressed = a_pressed;
		if (!a_pressed) {
			leftStickX = 0.0F;
			leftStickY = 0.0F;
		}
	}

	void Manager::SetLeftStickInput(float a_x, float a_y)
	{
		leftStickX = a_x;
		leftStickY = a_y;
	}

	void Manager::SetInputManagerAvailable(bool a_available)
	{
		inputManagerAvailable = a_available;
		if (!a_available) {
			ResetManagedInput();
		}
		logger::info(
			"Input Manager camera controls {}",
			a_available ? "enabled" : "unavailable; native Alt/LB fallback enabled");
	}

	void Manager::SetManagedMovementState(
		MovementButton a_button,
		bool a_pressed)
	{
		switch (a_button) {
		case MovementButton::kForward:
			managedForwardPressed = a_pressed;
			break;
		case MovementButton::kBack:
			managedBackPressed = a_pressed;
			break;
		case MovementButton::kLeft:
			managedLeftPressed = a_pressed;
			break;
		case MovementButton::kRight:
			managedRightPressed = a_pressed;
			break;
		}
	}

	void Manager::SetManagedVerticalMovementState(bool a_up, bool a_pressed)
	{
		(a_up ? managedUpPressed : managedDownPressed) = a_pressed;
	}

	bool Manager::HasManagedMovementInput() const noexcept
	{
		return managedForwardPressed ||
		       managedBackPressed ||
		       managedLeftPressed ||
		       managedRightPressed ||
		       managedUpPressed ||
		       managedDownPressed;
	}

	void Manager::ResetManagedInput() noexcept
	{
		managedForwardPressed = false;
		managedBackPressed = false;
		managedLeftPressed = false;
		managedRightPressed = false;
		managedUpPressed = false;
		managedDownPressed = false;
	}

	bool Manager::IsCameraControlled() const noexcept
	{
		return mode != Mode::kAttached;
	}

	bool Manager::IsMovementEnabledForCurrentMode() const noexcept
	{
		switch (mode) {
		case Mode::kFrozen:
			return MovementSettings::moveOnFreeze;
		case Mode::kReleased:
			return MovementSettings::moveOnRelease;
		case Mode::kFollowing:
			return MovementSettings::moveOnFollow;
		case Mode::kAttached:
		default:
			return false;
		}
	}

	bool Manager::CaptureCurrentTransform(RE::NiTransform& a_transform)
	{
		const auto camera = RE::PlayerCamera::GetSingleton();
		if (!camera || !camera->cameraRoot) {
			logger::warn("Could not change camera mode: the player camera is unavailable");
			return false;
		}

		a_transform = camera->cameraRoot->world;
		return true;
	}

	void Manager::ApplyWorldTransform(RE::NiNode& a_root, const RE::NiTransform& a_transform)
	{
		a_root.local = a_root.parent ?
			a_root.parent->world.Invert() * a_transform :
			a_transform;

		RE::NiUpdateData updateData{};
		a_root.Update(updateData);
	}

	void Manager::InitializeFollowingRotation()
	{
		auto forward =
			cameraWorldTransform.rotate * RE::NiPoint3{ 0.0F, 1.0F, 0.0F };
		if (forward.Unitize() == 0.0F) {
			forward = { 0.0F, 1.0F, 0.0F };
		}

		followYaw = std::atan2(forward.x, forward.y);
		followPitch = std::atan2(
			-forward.z,
			std::sqrt(forward.x * forward.x + forward.y * forward.y));

		const auto levelRotation = BuildLookAtRotation(forward, 0.0F);
		auto capturedRight = cameraWorldTransform.rotate.GetVectorX();
		if (capturedRight.Unitize() == 0.0F) {
			capturedRight = levelRotation.GetVectorX();
		}
		followRoll = std::atan2(
			capturedRight.Dot(levelRotation.GetVectorZ()),
			capturedRight.Dot(levelRotation.GetVectorX()));
	}

	void Manager::UpdateFollowingRotation(float a_deltaTime)
	{
		const auto player = RE::PlayerCharacter::GetSingleton();
		if (!player) {
			return;
		}

		auto target = player->GetLookingAtLocation();
		target.z += FollowSettings::targetHeightOffset;
		auto direction = target - cameraWorldTransform.translate;
		if (direction.Unitize() == 0.0F) {
			return;
		}

		const auto desiredYaw = std::atan2(direction.x, direction.y);
		const auto desiredPitch = std::atan2(
			-direction.z,
			std::sqrt(
				direction.x * direction.x +
				direction.y * direction.y));

		followYaw = InterpolateAngle(
			followYaw,
			desiredYaw,
			a_deltaTime,
			FollowSettings::yawSpeed);
		followPitch = InterpolateAngle(
			followPitch,
			desiredPitch,
			a_deltaTime,
			FollowSettings::pitchSpeed);

		const auto pitchCosine = std::cos(followPitch);
		const RE::NiPoint3 forward{
			pitchCosine * std::sin(followYaw),
			pitchCosine * std::cos(followYaw),
			-std::sin(followPitch)
		};
		cameraWorldTransform.rotate =
			BuildLookAtRotation(forward, followRoll);
	}

	void Manager::UpdateControlledPosition(float a_deltaTime)
	{
		auto forward = cameraWorldTransform.rotate * RE::NiPoint3{ 0.0F, 1.0F, 0.0F };

		// Alt+WASD walks on a horizontal plane; vertical movement is explicit.
		forward.z = 0.0F;
		if (forward.Unitize() == 0.0F) {
			forward = { 0.0F, 1.0F, 0.0F };
		}

		auto right = cameraWorldTransform.rotate * RE::NiPoint3{ 1.0F, 0.0F, 0.0F };
		right.z = 0.0F;
		if (right.Unitize() == 0.0F) {
			right = { 1.0F, 0.0F, 0.0F };
		}

		float inputX = 0.0F;
		float inputY = 0.0F;
		float inputZ = 0.0F;

		if (inputManagerAvailable) {
			inputY += managedForwardPressed ? 1.0F : 0.0F;
			inputY -= managedBackPressed ? 1.0F : 0.0F;
			inputX += managedRightPressed ? 1.0F : 0.0F;
			inputX -= managedLeftPressed ? 1.0F : 0.0F;
			inputZ += managedUpPressed ? 1.0F : 0.0F;
			inputZ -= managedDownPressed ? 1.0F : 0.0F;
		} else {
			if (IsKeyboardCameraControlActive()) {
				inputY += forwardPressed ? 1.0F : 0.0F;
				inputY -= backPressed ? 1.0F : 0.0F;
				inputX += rightPressed ? 1.0F : 0.0F;
				inputX -= leftPressed ? 1.0F : 0.0F;

				const auto inputManager = RE::BSInputDeviceManager::GetSingleton();
				const auto keyboard = inputManager ? inputManager->GetKeyboard() : nullptr;
				if (keyboard) {
					if (IsPressed(*keyboard, RE::BSKeyboardDevice::Key::kSpacebar)) {
						inputZ += 1.0F;
					}
					if (IsPressed(*keyboard, RE::BSKeyboardDevice::Key::kLeftControl) ||
						IsPressed(*keyboard, RE::BSKeyboardDevice::Key::kRightControl)) {
						inputZ -= 1.0F;
					}
				}
			}

			if (IsGamepadCameraControlActive()) {
				const auto stickLength = std::sqrt(
					leftStickX * leftStickX + leftStickY * leftStickY);
				if (stickLength > kLeftStickDeadzone) {
					const auto scaledLength = std::clamp(
						(stickLength - kLeftStickDeadzone) /
							(1.0F - kLeftStickDeadzone),
						0.0F,
						1.0F);
					inputX += (leftStickX / stickLength) * scaledLength;
					inputY += (leftStickY / stickLength) * scaledLength;
				}
			}
		}

		auto direction = right * inputX + forward * inputY;
		direction.z += inputZ;
		const auto directionLength = direction.Length();
		if (directionLength > 0.0F) {
			if (directionLength > 1.0F) {
				direction /= directionLength;
			}
			cameraWorldTransform.translate += direction * (kMovementSpeed * a_deltaTime);
		}
	}
}
