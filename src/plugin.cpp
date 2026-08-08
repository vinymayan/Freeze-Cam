#include "logger.h"

#include "Events.h"
#include "Hooks.h"
#include "InputManagerAPI.h"
#include "Manager.h"
#include "Settings.h"

namespace
{
	bool postLoadReceived{ false };
	bool dataLoaded{ false };
	bool inputManagerInitialized{ false };

	void ReconcileInputManager()
	{
		if (!dataLoaded || !InputManagerAPI::API) {
			return;
		}

		if (InputManagerAPI::API->GetInputCount(0) == 0) {
			logger::info(
				"Input Manager Action catalog is not ready; default reconciliation deferred");
			return;
		}

		CinematicCamera::ModMenu::UnregisterAllInputs();
		CinematicCamera::ModMenu::EnsureDefaultInputs();
		CinematicCamera::ModMenu::RegisterAllInputs();
		logger::info("Cinematic Camera Input Manager bindings reconciled");
	}

	void RegisterMenuIfReady()
	{
		if (postLoadReceived && InputManagerAPI::API) {
			CinematicCamera::ModMenu::Register();
		}
	}

	void InitializeInputManager()
	{
		if (!dataLoaded ||
			inputManagerInitialized ||
			!InputManagerAPI::API) {
			return;
		}

		auto& manager = CinematicCamera::Manager::GetSingleton();
		manager.SetInputManagerAvailable(true);
		CinematicCamera::ModMenu::LoadSettings();
		// Register persisted bindings immediately, then reconcile against the
		// complete Input Manager Action list on the following game task.
		CinematicCamera::ModMenu::RegisterAllInputs();
		inputManagerInitialized = true;
		if (const auto tasks = SKSE::GetTaskInterface()) {
			tasks->AddTask(ReconcileInputManager);
		} else {
			ReconcileInputManager();
		}
		logger::info("Cinematic Camera Input Manager integration detected");
	}

	void FindInputManager()
	{
		InputManagerAPI::RequestAPIDirect();
		if (!InputManagerAPI::API) {
			InputManagerAPI::RequestAPI();
		}
		RegisterMenuIfReady();
		InitializeInputManager();
	}
}

void OnMessage(SKSE::MessagingInterface::Message* a_message)
{
	if (a_message->type == InputManagerAPI::kMessage_ProvideAPI) {
		InputManagerAPI::ReceiveAPI(a_message);
		if (InputManagerAPI::API) {
			logger::info("Input Manager API received");
			RegisterMenuIfReady();
			InitializeInputManager();
		}
		return;
	}

	if (a_message->type == SKSE::MessagingInterface::kPostLoad) {
		postLoadReceived = true;
		FindInputManager();
	}

	if (a_message->type == SKSE::MessagingInterface::kDataLoaded) {
		CinematicCamera::Hooks::Install();
		dataLoaded = true;
		FindInputManager();
		if (!InputManagerAPI::API) {
			CinematicCamera::Manager::GetSingleton().SetInputManagerAvailable(false);
		}
	}

	if (a_message->type == SKSE::MessagingInterface::kNewGame ||
		a_message->type == SKSE::MessagingInterface::kPostLoadGame) {
		CinematicCamera::Manager::GetSingleton().Reset();
		CinematicCamera::InputManagerListener::GetSingleton().Reset();
	}
}

SKSEPluginLoad(const SKSE::LoadInterface* a_skse)
{
	SetupLog();
	logger::info("Cinematic Camera plugin loaded");
	SKSE::Init(a_skse);
	CinematicCamera::InputManagerListener::GetSingleton().Register();
	SKSE::GetMessagingInterface()->RegisterListener(OnMessage);
	return true;
}
