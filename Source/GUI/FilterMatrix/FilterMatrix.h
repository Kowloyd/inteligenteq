#pragma once
#include "../MainWindow/EditorContext.h"

/** All 32 filters in one table, every field editable. */
class FilterMatrix : public juce::Component, public Refreshable
{
public:
    explicit FilterMatrix (EditorContext&);
    ~FilterMatrix() override;
    void paint (juce::Graphics&) override;
    void resized () override;
    void refresh () override;

private:
    struct Row;
    EditorContext& ctx;
    juce::OwnedArray<Row> rows;
};
