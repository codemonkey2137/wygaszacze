#include "audio.hpp"
#include <algorithm>
#include <cmath>

#pragma comment(lib,"winmm.lib")
namespace mb {
bool AudioSynth::initialize(){
    WAVEFORMATEX f{};f.wFormatTag=WAVE_FORMAT_PCM;f.nChannels=1;f.nSamplesPerSec=kRate;f.wBitsPerSample=16;f.nBlockAlign=2;f.nAvgBytesPerSec=kRate*2;
    if(waveOutOpen(&out_,WAVE_MAPPER,&f,0,0,CALLBACK_NULL)!=MMSYSERR_NOERROR){out_=nullptr;return false;}
    for(int i=0;i<kBuffers;++i){hdr_[i]={};hdr_[i].lpData=reinterpret_cast<LPSTR>(data_[i].data());hdr_[i].dwBufferLength=DWORD(kSamples*sizeof(int16_t));if(waveOutPrepareHeader(out_,&hdr_[i],sizeof(WAVEHDR))!=MMSYSERR_NOERROR)return false;hdr_[i].dwFlags|=WHDR_DONE;}
    return true;
}
void AudioSynth::shutdown(){if(!out_)return;waveOutReset(out_);for(auto& h:hdr_)waveOutUnprepareHeader(out_,&h,sizeof(WAVEHDR));waveOutClose(out_);out_=nullptr;}
void AudioSynth::triggerImpact(float impulse,float speed){
    if(!out_)return;for(int tries=0;tries<kBuffers;++tries){int i=(cursor_+tries)%kBuffers;if(!(hdr_[i].dwFlags&WHDR_DONE))continue;cursor_=(i+1)%kBuffers;float amp=std::clamp(impulse*0.18f,0.04f,0.55f),f0=220.f+std::clamp(speed,0.f,8.f)*55.f;for(int n=0;n<kSamples;++n){float t=float(n)/kRate,env=std::exp(-t*28.f),phase=6.2831853f*(f0*t+120.f*t*t);float s=std::sin(phase)+0.28f*std::sin(phase*1.83f);data_[i][n]=int16_t(std::clamp(s*env*amp,-1.f,1.f)*32767.f);}hdr_[i].dwFlags&=~WHDR_DONE;waveOutWrite(out_,&hdr_[i],sizeof(WAVEHDR));return;}
}
}
