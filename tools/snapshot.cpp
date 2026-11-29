// Dev tool: plays a synthetic vocal through the real processor in real time,
// lets the GUI meters run, then saves a PNG of the editor.
//   cmake -DGOLDOPTO_BUILD_SNAPSHOT=ON ... && ./GoldOptoSnapshot out.png
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <thread>
#include <atomic>
#include <cmath>

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const double sr = 48000.0; const int block = 480;
    GoldOptoAudioProcessor proc;
    proc.setPlayConfigDetails (2, 2, sr, block);
    proc.prepareToPlay (sr, block);
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    ed->setSize (1100, 710);

    std::atomic<bool> run { true };
    std::thread audio ([&]
    {
        juce::AudioBuffer<float> buf (2, block); juce::MidiBuffer midi;
        double ph = 0, t = 0; juce::Random rng (3);
        auto next = std::chrono::steady_clock::now();
        while (run)
        {
            for (int i = 0; i < block; ++i, t += 1.0 / sr)
            {
                const double syl = std::fmod (t, 0.42);
                const int    idx = (int) (t / 0.42);
                const float  loud = (idx % 3 == 0) ? 0.05f : (idx % 3 == 1 ? 0.22f : 0.11f);  // uneven singer
                const float  env = syl < 0.34 ? (float) std::sin (juce::MathConstants<double>::pi * syl / 0.34) : 0.0f;
                const double f0 = 170.0 + 40.0 * std::sin (t * 1.3);
                ph += f0 / sr;
                float v = 0;
                for (int h = 1; h <= 24; ++h)
                {
                    const double fh = f0 * h;
                    const float formant = (float) (1.0 + 2.5 * std::exp (-std::pow ((fh - 700) / 250, 2)) + 1.8 * std::exp (-std::pow ((fh - 2600) / 500, 2)));
                    v += formant / (float) h * (float) std::sin (juce::MathConstants<double>::twoPi * ph * h);
                }
                float sib = (syl > 0.28 && syl < 0.34 && idx % 2 == 0) ? 0.25f * (rng.nextFloat() * 2 - 1) : 0.0f;
                float boom = (syl < 0.05 && idx % 4 == 1) ? 0.5f * (float) std::sin (juce::MathConstants<double>::twoPi * 90.0 * t) : 0.0f;
                const float s = loud * env * 0.25f * v + 0.6f * sib * loud * 4 + boom * env + 0.0005f * (rng.nextFloat() - 0.5f);
                buf.setSample (0, i, s); buf.setSample (1, i, s * 0.95f);
            }
            proc.processBlock (buf, midi);
            next += std::chrono::microseconds ((int) (1.0e6 * block / sr));
            std::this_thread::sleep_until (next);
        }
    });

    const juce::String out = argc > 1 ? argv[1] : "snapshot.png";
    juce::Timer::callAfterDelay (7000, [&]
    {
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
        juce::File f (juce::File::getCurrentWorkingDirectory().getChildFile (out));
        f.deleteFile();
        juce::FileOutputStream os (f);
        juce::PNGImageFormat().writeImageToStream (img, os);
        run = false;
        juce::MessageManager::getInstance()->stopDispatchLoop();
    });
    juce::MessageManager::getInstance()->runDispatchLoop();
    audio.join();
    ed.reset();
    return 0;
}
