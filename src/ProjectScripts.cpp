#include "ProjectScripts.h"
#include "ScriptRegistry.h"
#include <cmath>

namespace
{
    class PulseScale final : public Script
    {
    public:
        void onStart(ScriptContext& context) override {initial_=context.object().scale;}
        void onUpdate(ScriptContext& context,float dt) override
        {
            time_+=dt;
            context.setScale(initial_*(1+context.parameters().x*std::sin(time_*context.rate())));
        }
    private:
        float initial_=1,time_=0;
    };
}

void registerProjectScripts(ScriptRegistry& registry)
{
    registry.add<PulseScale>(L"PulseScale",{Config::Editor::SCALE_STEP,0,0});
}
