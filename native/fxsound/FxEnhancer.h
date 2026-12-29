#pragma once

// FxSound DSP를 88emuPlayer 출력에 붙이는 얕은 연결층
namespace fxenh
{
	void prepare(double _sampleRate);
	void process(float* _left, float* _right, int _numSamples);
	void showWindow();
}
