// Listening-only VST3 wrapper. Original C DSP cores compiled separately.
#include "public.sdk/source/vst/vstsinglecomponenteffect.h"
#include "public.sdk/source/main/pluginfactory.h"
#include "pluginterfaces/vst/ivstparameterchanges.h"
#include "base/source/fstreamer.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>

extern "C" {
#if CPFX_KIND == 0
#include "../classic.h"
#elif CPFX_KIND == 1
#include "../poly.h"
#elif CPFX_KIND == 2
#include "../octave.h"
#else
#include "../adt.h"
#endif
}

#if CPFX_KIND == 0
#define CPFX_NAME "CP100FX Classic Pitch"
#elif CPFX_KIND == 1
#define CPFX_NAME "CP100FX Poly Pitch"
#elif CPFX_KIND == 2
#define CPFX_NAME "CP100FX Poly Octaver"
#else
#define CPFX_NAME "CP100FX ADT"
#endif

namespace CPFX {
using namespace Steinberg;
using namespace Steinberg::Vst;
enum : ParamID { bypass=0, pitch, mix, quality, expression, heel, toe, whammy,
                 dry, down, up, tightness, count };

class Plugin final : public SingleComponentEffect {
public:
    static FUnknown* createInstance(void*) { return static_cast<IComponent*>(new Plugin); }

    tresult PLUGIN_API initialize(FUnknown* context) override
    {
        auto result=SingleComponentEffect::initialize(context);
        if(result!=kResultOk)return result;
        addAudioInput(STR16("Input (L used)"), SpeakerArr::kStereo);
        addAudioOutput(STR16("Output"), SpeakerArr::kStereo);
        addToggle(STR16("Bypass"),bypass,0.,true);
#if CPFX_KIND <= 1
        addRange(STR16("Pitch"),pitch,STR16("st"),-24.,24.,12.);
        addRange(STR16("Mix"),mix,STR16("%"),0.,100.,100.);
        auto* q=new StringListParameter(STR16("Mode"),quality);
        q->appendString(STR16("Fast"));
        q->appendString(STR16("Medium"));
        q->appendString(STR16("Slow"));
        parameters.addParameter(q);
        values[quality].store(0.f);
        addToggle(STR16("Whammy"),whammy,0.,false);
        addRange(STR16("Expression"),expression,STR16("%"),0.,100.,0.);
        addRange(STR16("Heel"),heel,STR16("st"),-24.,24.,0.);
        addRange(STR16("Toe"),toe,STR16("st"),-24.,24.,12.);
#elif CPFX_KIND == 2
        addRange(STR16("Dry"),dry,STR16("%"),0.,100.,100.);
        addRange(STR16("Octave Down"),down,STR16("%"),0.,100.,50.);
        addRange(STR16("Octave Up"),up,STR16("%"),0.,100.,50.);
#else
        addRange(STR16("Tightness"),tightness,STR16("%"),0.,100.,50.);
        addRange(STR16("Effect Level"),mix,STR16("%"),0.,100.,100.);
#endif
        initCore();
        return kResultOk;
    }

    tresult PLUGIN_API setBusArrangements(SpeakerArrangement* in,int32 ni,
                                          SpeakerArrangement* out,int32 no) override
    {
        if(ni!=1 || no!=1)return kResultFalse;
        auto ic=SpeakerArr::getChannelCount(in[0]);
        auto oc=SpeakerArr::getChannelCount(out[0]);
        if(ic<1 || ic>2 || oc<1 || oc>2)return kResultFalse;
#if CPFX_KIND == 3
        if(oc!=2)return kResultFalse;
#endif
        return SingleComponentEffect::setBusArrangements(in,ni,out,no);
    }

    tresult PLUGIN_API canProcessSampleSize(int32 size) override
    { return size==kSample32?kResultTrue:kResultFalse; }

    tresult PLUGIN_API setActive(TBool active) override
    {
        if(active)initCore();
        return SingleComponentEffect::setActive(active);
    }
    tresult PLUGIN_API setProcessing(TBool) override { return kResultOk; }

    // Intentional live audition: no host delay compensation. See README.
    uint32 PLUGIN_API getLatencySamples() override {return 0;}
    uint32 PLUGIN_API getTailSamples() override
    {
#if CPFX_KIND == 2
        return 48000; // conservative IIR ringdown for offline render
#elif CPFX_KIND == 3
        return 2048;
#else
        return 2048;
#endif
    }

    tresult PLUGIN_API process(ProcessData& data) override
    {
        std::array<IParamValueQueue*,count> queues{};
        std::array<int32,count> cursor{};
        if(auto* changes=data.inputParameterChanges){
            for(int32 i=0;i<changes->getParameterCount();++i)
                if(auto* q=changes->getParameterData(i))
                    if(q->getParameterId()<count)queues[q->getParameterId()]=q;
        }
        // A no-audio parameter flush must also reach the core on next process.
        if(data.numSamples<=0 || data.numInputs<1 || data.numOutputs<1){
            for(unsigned id=0;id<count;++id)
                if(auto* q=queues[id]){
                    int32 off=0;ParamValue v=0;
                    if(q->getPointCount() && q->getPoint(q->getPointCount()-1,off,v)==kResultTrue)
                        store(id,v);
                }
            return kResultOk;
        }
        if(data.symbolicSampleSize!=kSample32)return kResultFalse;
        auto& in=data.inputs[0];auto& out=data.outputs[0];
        if(in.numChannels<1 || out.numChannels<1 || !in.channelBuffers32 || !out.channelBuffers32)
            return kResultFalse;
        if(!in.channelBuffers32[0] || !out.channelBuffers32[0])return kResultFalse;
        int32 start=0;
        while(start<data.numSamples){
            int32 end=std::min(start+32,data.numSamples);
            // Split at host automation points and 32-sample DSP boundaries.
            for(unsigned id=0;id<count;++id){
                auto* q=queues[id];if(!q)continue;
                while(cursor[id]<q->getPointCount()){
                    int32 off=0;ParamValue v=0;
                    if(q->getPoint(cursor[id],off,v)!=kResultTrue){++cursor[id];continue;}
                    if(off>start){end=std::min(end,off);break;}
                    store(id,v);++cursor[id];
                }
            }
            unsigned n=static_cast<unsigned>(end-start);
            applyControls();
            float left[32],right[32],originalL[32],originalR[32];
            for(unsigned i=0;i<n;++i){
                float x=(in.silenceFlags&1u)?0.f:in.channelBuffers32[0][start+i];
                float r=in.numChannels>1 && in.channelBuffers32[1]?
                    ((in.silenceFlags&2u)?0.f:in.channelBuffers32[1][start+i]):x;
                originalL[i]=left[i]=std::isfinite(x)?x:0.f;
                originalR[i]=std::isfinite(r)?r:0.f;
            }
#if CPFX_KIND == 0
            classic_pitch_process(&core,left,n);
#elif CPFX_KIND == 1
            // The PC keeps all three references warm for instantaneous A/B.
            // Target code will use only one mode, never three concurrent FFTs.
            float modes[3][32];
            for(unsigned m=0;m<3u;++m){
                std::copy_n(originalL,n,modes[m]);
                poly_pitch_process(&core[m],modes[m],n);
            }
            for(unsigned i=0;i<n;++i){
                if(!modeFade && activeMode!=requestedMode){
                    nextMode=requestedMode;modeFade=1;
                }
                left[i]=modes[activeMode][i];
                if(modeFade){
                    float g=float(modeFade)/128.f;
                    left[i]+=(modes[nextMode][i]-left[i])*g;
                    if(++modeFade>128u){activeMode=nextMode;modeFade=0;}
                }
            }
#elif CPFX_KIND == 2
            poly_octave_process(&core,left,n);
#else
            pitch_adt_process(&core,left,right,n);
#endif
#if CPFX_KIND != 3
            std::copy_n(left,n,right);
#endif
            const bool off=values[bypass].load()>.5f;
            for(unsigned i=0;i<n;++i){
                out.channelBuffers32[0][start+i]=off?originalL[i]:left[i];
                if(out.numChannels>1 && out.channelBuffers32[1])
                    out.channelBuffers32[1][start+i]=off?originalR[i]:right[i];
            }
            start=end;
        }
        out.silenceFlags=0;
        return kResultOk;
    }

    tresult PLUGIN_API getState(IBStream* stream) override
    {
        if(!stream)return kResultFalse;
        IBStreamer s(stream,kLittleEndian);
        if(!s.writeInt32(1))return kResultFalse;
        for(auto& v:values)if(!s.writeFloat(v.load()))return kResultFalse;
        return kResultOk;
    }
    tresult PLUGIN_API setState(IBStream* stream) override
    {
        if(!stream)return kResultFalse;
        IBStreamer s(stream,kLittleEndian);int32 version=0;
        std::array<float,count> temp{};
        if(!s.readInt32(version)||version!=1)return kResultFalse;
        for(auto& v:temp)if(!s.readFloat(v)||!std::isfinite(v)||v<0.f||v>1.f)return kResultFalse;
        for(unsigned id=0;id<count;++id){
            values[id].store(temp[id]);
            if(parameters.getParameter(id))setParamNormalized(id,temp[id]);
        }
        return kResultOk;
    }

private:
    std::array<std::atomic<float>,count> values{};
    std::array<float,count> applied{};
#if CPFX_KIND == 0
    classic_pitch core{};
#elif CPFX_KIND == 1
    poly_pitch core[3]{};
    unsigned activeMode=0,nextMode=0,requestedMode=0,modeFade=0;
#elif CPFX_KIND == 2
    poly_octave core{};
#else
    pitch_adt core{};
#endif
    void store(unsigned id,ParamValue v)
    {
        if(std::isfinite(v))values[id].store(float(std::clamp(v,0.,1.)),std::memory_order_relaxed);
    }
    void addRange(const TChar* name,ParamID id,const TChar* unit,double lo,double hi,double def)
    {
        auto* p=new RangeParameter(name,id,unit,lo,hi,def);
        p->setPrecision(1);parameters.addParameter(p);values[id].store(float((def-lo)/(hi-lo)));
    }
    void addToggle(const TChar* name,ParamID id,double def,bool isBypass)
    {
        parameters.addParameter(name,nullptr,1,def,ParameterInfo::kCanAutomate|
            (isBypass?ParameterInfo::kIsBypass:0),id);
        values[id].store(float(def));
    }
    void initCore()
    {
        applied.fill(-1.f);
#if CPFX_KIND == 0
        classic_pitch_init(&core);
#elif CPFX_KIND == 1
        for(unsigned i=0;i<3u;++i)poly_pitch_init(&core[i],i);
        activeMode=nextMode=requestedMode=unsigned(values[quality].load()*2.f+.5f);modeFade=0;
#elif CPFX_KIND == 2
        poly_octave_init(&core);
#else
        pitch_adt_init(&core,42u);
#endif
        applyControls();
#if CPFX_KIND == 0
        classic_pitch_enable(&core,1);
#elif CPFX_KIND == 2
        poly_octave_enable(&core,1);
#elif CPFX_KIND == 3
        pitch_adt_enable(&core,1);
#endif
    }
    void applyControls()
    {
        std::array<float,count> v{};
        for(unsigned i=0;i<count;++i)v[i]=values[i].load(std::memory_order_relaxed);
        if(v==applied)return;
        applied=v;
#if CPFX_KIND <= 1
        const float semis=v[whammy]>.5f?
            -24.f+48.f*(v[heel]+(v[toe]-v[heel])*v[expression]):
            -24.f+48.f*v[pitch];
        unsigned mode=unsigned(v[quality]*2.f+.5f);
#if CPFX_KIND == 0
        classic_pitch_set(&core,semis*100.f,v[mix]);
        classic_pitch_mode(&core,mode);
#else
        requestedMode=mode;
        for(auto& s:core)poly_pitch_set(&s,semis*100.f,v[mix]);
#endif
#elif CPFX_KIND == 2
        poly_octave_set(&core,v[dry],v[down],v[up]);
#else
        pitch_adt_set(&core,v[tightness],v[mix]);
#endif
    }
};
}
using namespace Steinberg;
using namespace Steinberg::Vst;
BEGIN_FACTORY("CP100FX", "https://github.com/DIME-TILL-DEATH/cp100fx-SHARC", "", PFactoryInfo::kNoFlags)
DEF_CLASS2(INLINE_UID(0xB0F10001,0xCC104854,0xA1F30000,0x32187610+CPFX_KIND),
 PClassInfo::kManyInstances,kVstAudioEffectClass,CPFX_NAME,0,"Fx","0.1.0",kVstVersionString,CPFX::Plugin::createInstance)
END_FACTORY
