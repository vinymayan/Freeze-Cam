#pragma once

namespace InputManagerAPI
{
	constexpr const char* PluginName = "InputManager";
	constexpr std::uint32_t kMessage_RequestAPI = 8085;
	constexpr std::uint32_t kMessage_ProvideAPI = 8086;
	constexpr std::uint32_t VKEY_DIR_UP = 5000;
	constexpr std::uint32_t VKEY_DIR_DOWN = 5001;
	constexpr std::uint32_t VKEY_DIR_LEFT = 5002;
	constexpr std::uint32_t VKEY_DIR_RIGHT = 5003;
	constexpr std::uint32_t VKEY_DIR_UPRIGHT = 5004;
	constexpr std::uint32_t VKEY_DIR_UPLEFT = 5005;
	constexpr std::uint32_t VKEY_DIR_DOWNRIGHT = 5006;
	constexpr std::uint32_t VKEY_DIR_DOWNLEFT = 5007;

	struct ActionInfo
	{
		int id;
		const char* name;
		std::uint32_t pcMainKey;
		int pcMainAction;
		int pcMainTapCount;
		std::uint32_t pcModifierKey;
		int pcModAction;
		int pcModTapCount;
		std::uint32_t gamepadMainKey;
		int gamepadMainAction;
		int gamepadMainTapCount;
		std::uint32_t gamepadModifierKey;
		int gamepadModAction;
		int gamepadModTapCount;
		int gamepadGestureStick;
		bool useCustomTimings;
		float holdDuration;
		float tapWindow;
		bool isValid;
	};

	struct MotionInfo
	{
		int id;
		const char* name;
		float timeWindow;
		std::uint32_t pcSequence[20];
		int pcSequenceLength;
		std::uint32_t padSequence[20];
		int padSequenceLength;
		bool isValid;
	};

	class IInputManager
	{
	public:
		virtual ~IInputManager() = default;

		virtual std::size_t GetInputCount(int a_inputType) = 0;
		virtual const char* GetInputName(int a_inputType, int a_inputID) = 0;
		virtual int CreateInput(int a_inputType, const char* a_inputName) = 0;
		virtual bool DeleteInput(int a_inputType, int a_inputID) = 0;
		virtual void UpdateListener(
			int a_inputType,
			int a_inputID,
			const char* a_modName,
			const char* a_purpose,
			bool a_isRegistering,
			const int* a_validMainActions = nullptr,
			int a_mainCount = 0,
			const int* a_validModActions = nullptr,
			int a_modCount = 0) = 0;
		virtual std::size_t GetListenerCount(int a_inputType, int a_inputID) = 0;
		virtual const char* GetListenerModName(
			int a_inputType,
			int a_inputID,
			std::size_t a_index) = 0;
		virtual ActionInfo GetActionInfo(int a_actionID) = 0;
		virtual bool UpdateActionMapping(
			int a_actionID,
			const ActionInfo& a_newMapping) = 0;
		virtual MotionInfo GetMotionInfo(int a_motionID) = 0;
		virtual bool UpdateMotionMapping(
			int a_motionID,
			const MotionInfo& a_newMapping) = 0;
	};

	inline IInputManager* API = nullptr;

	inline void RequestAPI()
	{
		if (const auto messaging = SKSE::GetMessagingInterface()) {
			messaging->Dispatch(kMessage_RequestAPI, nullptr, 0, nullptr);
		}
	}

	inline void ReceiveAPI(SKSE::MessagingInterface::Message* a_message)
	{
		if (a_message &&
			a_message->type == kMessage_ProvideAPI &&
			a_message->data) {
			API = static_cast<IInputManager*>(a_message->data);
		}
	}

	inline IInputManager* RequestAPIDirect()
	{
		const auto module = GetModuleHandleW(L"InputManager.dll");
		if (!module) {
			return nullptr;
		}

		const auto getAPI = reinterpret_cast<void* (*)()>(
			GetProcAddress(module, "GetInputManagerAPI"));
		if (getAPI) {
			API = static_cast<IInputManager*>(getAPI());
		}
		return API;
	}
}
