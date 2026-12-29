#include "FxEnhancer.h"

#include "juce_gui_basics/juce_gui_basics.h"

#include "DfxDsp.h"

#include <algorithm>
#include <atomic>

namespace fxenh
{
	namespace
	{
		struct Engine
		{
			DfxDsp dsp;
			juce::CriticalSection lock;
			std::atomic<bool> enabled{false};
			bool ready = false;

			Engine()
			{
				for(int i = 0; i < DfxDsp::NumEffects; ++i)
					dsp.setEffectValue(static_cast<DfxDsp::Effect>(i), 0.0f);
			}
		};

		Engine& engine()
		{
			// 종료 순서 문제를 피하려고 해제하지 않는다
			static auto* e = new Engine();
			return *e;
		}

		class Panel final : public juce::Component
		{
		public:
			Panel()
			{
				auto& e = engine();
				power.setButtonText("Enhancer On");
				power.setToggleState(e.enabled.load(), juce::dontSendNotification);
				power.onClick = [this]
				{
					auto& en = engine();
					const bool on = power.getToggleState();
					const juce::ScopedLock sl(en.lock);
					if(on)
					{
						en.dsp.powerOn(true);
						en.dsp.eqOn(true);
					}
					en.enabled.store(on);
				};
				addAndMakeVisible(power);

				const char* names[] = {"Fidelity", "Ambience", "Surround", "Dynamic Boost", "Bass"};
				for(int i = 0; i < DfxDsp::NumEffects; ++i)
				{
					auto* s = effects.add(new juce::Slider(juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight));
					s->setRange(0.0, 10.0, 0.1);
					s->setValue(e.dsp.getEffectValue(static_cast<DfxDsp::Effect>(i)) * 10.0, juce::dontSendNotification);
					s->onValueChange = [s, i]
					{
						auto& en = engine();
						const juce::ScopedLock sl(en.lock);
						en.dsp.setEffectValue(static_cast<DfxDsp::Effect>(i), static_cast<float>(s->getValue()));
					};
					addAndMakeVisible(s);
					addLabel(names[i]);
				}

				const int bands = e.dsp.getNumEqBands();
				for(int i = 0; i < bands; ++i)
				{
					auto* s = eq.add(new juce::Slider(juce::Slider::LinearVertical, juce::Slider::NoTextBox));
					s->setRange(-12.0, 12.0, 0.5);
					s->setValue(e.dsp.getEqBandBoostCut(i), juce::dontSendNotification);
					s->setDoubleClickReturnValue(true, 0.0);
					s->setPopupDisplayEnabled(true, true, this);
					s->onValueChange = [s, i]
					{
						auto& en = engine();
						const juce::ScopedLock sl(en.lock);
						en.dsp.setEqBandBoostCut(i, static_cast<float>(s->getValue()));
					};
					addAndMakeVisible(s);
					const auto f = e.dsp.getEqBandFrequency(i);
					addLabel(f >= 1000.0f ? juce::String(f / 1000.0f, 1) + "k" : juce::String(juce::roundToInt(f)));
				}

				setSize(std::max(520, bands * 36 + 20), 390);
			}

			void resized() override
			{
				power.setBounds(10, 8, 200, 26);
				for(int i = 0; i < effects.size(); ++i)
				{
					labels[i]->setBounds(10, 40 + i * 30, 120, 24);
					effects[i]->setBounds(130, 40 + i * 30, getWidth() - 140, 24);
				}
				for(int i = 0; i < eq.size(); ++i)
				{
					eq[i]->setBounds(10 + i * 36, 195, 34, 165);
					labels[effects.size() + i]->setBounds(8 + i * 36, 362, 38, 20);
				}
			}

		private:
			void addLabel(const juce::String& _text)
			{
				auto* l = labels.add(new juce::Label({}, _text));
				l->setFont(juce::FontOptions(13.0f));
				addAndMakeVisible(l);
			}

			juce::ToggleButton power;
			juce::OwnedArray<juce::Slider> effects, eq;
			juce::OwnedArray<juce::Label> labels;
		};

		class Window final : public juce::DocumentWindow, public juce::DeletedAtShutdown
		{
		public:
			Window() : juce::DocumentWindow("FxSound Enhancer", juce::Colour(0xff25272b),
				juce::DocumentWindow::minimiseButton | juce::DocumentWindow::closeButton)
			{
				setUsingNativeTitleBar(true);
				setContentOwned(new Panel(), true);
				centreWithSize(getWidth(), getHeight());
			}

			// 닫기는 최소화로 처리해 작업 표시줄에서 다시 열 수 있게 한다
			void closeButtonPressed() override { setMinimised(true); }
		};
	}

	void prepare(const double _sampleRate)
	{
		auto& e = engine();
		const juce::ScopedLock sl(e.lock);
		// 32비트 형식은 float 샘플로 처리된다
		e.ready = e.dsp.setSignalFormat(32, 2, juce::roundToInt(_sampleRate), 32) == 0;
	}

	void process(float* _left, float* _right, const int _numSamples)
	{
		auto& e = engine();
		if(!e.enabled.load())
			return;
		const juce::ScopedTryLock sl(e.lock);
		if(!sl.isLocked() || !e.ready)
			return;

		constexpr int block = 1024;
		float in[block * 2], out[block * 2];
		for(int pos = 0; pos < _numSamples; pos += block)
		{
			const int n = std::min(block, _numSamples - pos);
			for(int i = 0; i < n; ++i)
			{
				in[i * 2] = _left[pos + i];
				in[i * 2 + 1] = _right[pos + i];
			}
			if(e.dsp.processAudio(reinterpret_cast<short*>(in), reinterpret_cast<short*>(out), n, 0) != 0)
				return;
			for(int i = 0; i < n; ++i)
			{
				_left[pos + i] = juce::jlimit(-1.0f, 1.0f, out[i * 2]);
				_right[pos + i] = juce::jlimit(-1.0f, 1.0f, out[i * 2 + 1]);
			}
		}
	}

	void showWindow()
	{
		static juce::Component::SafePointer<Window> window;
		if(!window)
			window = new Window();
		window->setVisible(true);
		window->setMinimised(false);
	}
}
