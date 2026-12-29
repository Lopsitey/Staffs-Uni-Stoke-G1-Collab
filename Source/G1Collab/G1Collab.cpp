// Fill out your copyright notice in the Description page of Project Settings.

#include "G1Collab.h"
#include "Modules/ModuleManager.h"
#include "STTSSessionLog.h"

class FG1CollabGameModule final : public FDefaultGameModuleImpl
{
public:
	virtual void StartupModule() override
	{
		FDefaultGameModuleImpl::StartupModule();
		STTSSessionLog::Start();
	}

	virtual void ShutdownModule() override
	{
		STTSSessionLog::Stop();
		FDefaultGameModuleImpl::ShutdownModule();
	}
};

IMPLEMENT_PRIMARY_GAME_MODULE(FG1CollabGameModule, G1Collab, "G1Collab");
