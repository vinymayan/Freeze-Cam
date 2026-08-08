#pragma once

#include <chrono>

namespace CinematicCamera
{
	class Manager
	{
	public:
		enum class MovementButton : std::uint8_t
		{
			kForward,
			kBack,
			kLeft,
			kRight
		};

		static Manager& GetSingleton();

		bool Toggle();
		bool SetEnabled(bool a_enabled);
		bool ToggleReleased();
		bool SetReleasedEnabled(bool a_enabled);
		bool ToggleFollowing();
		bool SetFollowingEnabled(bool a_enabled);
		void Reset();
		void ApplyCameraTransform();
		void SetMovementButtonState(MovementButton a_button, bool a_pressed);
		void SetVerticalMovementState(bool a_up, bool a_pressed);
		void SetGamepadModifierState(bool a_pressed);
		void SetLeftStickInput(float a_x, float a_y);
		void SetInputManagerAvailable(bool a_available);
		void SetManagedMovementState(MovementButton a_button, bool a_pressed);
		void SetManagedVerticalMovementState(bool a_up, bool a_pressed);

		[[nodiscard]] bool IsEnabled() const noexcept;
		[[nodiscard]] bool IsReleased() const noexcept;
		[[nodiscard]] bool IsFollowing() const noexcept;
		[[nodiscard]] bool IsInputManagerAvailable() const noexcept;
		[[nodiscard]] bool IsKeyboardCameraControlActive() const;
		[[nodiscard]] bool IsGamepadCameraControlActive() const noexcept;

	private:
		enum class Mode : std::uint8_t
		{
			kAttached,
			kFrozen,
			kReleased,
			kFollowing
		};

		bool CaptureCurrentTransform(RE::NiTransform& a_transform);
		void ApplyWorldTransform(RE::NiNode& a_root, const RE::NiTransform& a_transform);
		void UpdateControlledPosition(float a_deltaTime);
		void UpdateFollowingRotation(float a_deltaTime);
		void InitializeFollowingRotation();
		[[nodiscard]] bool IsCameraControlled() const noexcept;
		[[nodiscard]] bool IsMovementEnabledForCurrentMode() const noexcept;
		[[nodiscard]] bool HasManagedMovementInput() const noexcept;
		void ResetManagedInput() noexcept;

		RE::NiTransform                       cameraWorldTransform;
		std::chrono::steady_clock::time_point lastUpdateTime{};
		Mode                                  mode{ Mode::kAttached };
		bool                                  appliedSinceEnabled{ false };
		bool                                  forwardPressed{ false };
		bool                                  backPressed{ false };
		bool                                  leftPressed{ false };
		bool                                  rightPressed{ false };
		bool                                  upPressed{ false };
		bool                                  downPressed{ false };
		bool                                  gamepadModifierPressed{ false };
		bool                                  inputManagerAvailable{ false };
		bool                                  managedForwardPressed{ false };
		bool                                  managedBackPressed{ false };
		bool                                  managedLeftPressed{ false };
		bool                                  managedRightPressed{ false };
		bool                                  managedUpPressed{ false };
		bool                                  managedDownPressed{ false };
		float                                 leftStickX{ 0.0F };
		float                                 leftStickY{ 0.0F };
		float                                 followYaw{ 0.0F };
		float                                 followPitch{ 0.0F };
		float                                 followRoll{ 0.0F };
	};
}
