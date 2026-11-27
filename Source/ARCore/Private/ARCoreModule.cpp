#include "Modules/ModuleManager.h"
#include "ARTeams.h"

class FARCoreModule : public FDefaultModuleImpl
{
public:
	virtual void StartupModule() override
	{
		ARTeams::InstallAttitudeSolver();
	}
};

IMPLEMENT_MODULE(FARCoreModule, ARCore);
