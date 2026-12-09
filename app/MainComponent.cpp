#include "MainComponent.hpp"

MainComponent::MainComponent()
{
    setSize(1280, 800);
}

void MainComponent::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colour(0xff1e1f22));
}
