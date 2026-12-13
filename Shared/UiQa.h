// EEzy UI QA: headless layout checks for any plug-in editor (original code).
// Catches the usual JUCE layout bugs: clipped or zero-size components, truncated labels/combo text, overlapping panels,
// empty gaps (uncovered area) and rows that stop short of the right edge, at several window sizes.
// Usage (test harness): auto issues = eezy::uiqa::run (editor, content, 1300, 840, { 0.6, 1.0, 2.0 });  // empty = pass
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace eezy::uiqa
{
using juce::Component;

inline void walk (Component& c, Component& root, juce::StringArray& out, const juce::String& where)
{
    for (auto* ch : c.getChildren())
    {
        if (! ch->isVisible()) continue;
        const auto name = where + "/" + (ch->getName().isNotEmpty() ? ch->getName() : juce::String (typeid (*ch).name()));
        const auto b = ch->getBounds(), pb = c.getLocalBounds();
        if (b.getWidth() <= 0 || b.getHeight() <= 0) out.add ("zero-size: " + name);
        else if (! pb.expanded (1).contains (b)) out.add ("clipped by parent: " + name + " " + b.toString() + " in " + pb.toString());
        if (auto* l = dynamic_cast<juce::Label*> (ch))
        {
            if (l->getText().isNotEmpty() && juce::GlyphArrangement::getStringWidth (l->getFont(), l->getText()) > (float) l->getWidth() + 2.0f) out.add ("label truncated: '" + l->getText() + "' (" + juce::String (l->getWidth()) + "px)");
        }
        if (auto* cb = dynamic_cast<juce::ComboBox*> (ch))
        {
            if (cb->getText().isNotEmpty() && juce::GlyphArrangement::getStringWidth (juce::FontOptions (juce::jmin (14.0f, (float) cb->getHeight() * 0.55f)), cb->getText()) > (float) cb->getWidth() - 34.0f) out.add ("combo text truncated: '" + cb->getText() + "' (" + juce::String (cb->getWidth()) + "px)");
        }
        if (auto* s = dynamic_cast<juce::Slider*> (ch))
            if (s->getSliderStyle() == juce::Slider::RotaryHorizontalVerticalDrag && std::min (s->getWidth(), s->getHeight()) < 34) out.add ("knob too small to use (<34px): " + name);
        walk (*ch, root, out, name);
    }
}

// `content` is the component holding the panels in base (unscaled) coordinates.
inline void layoutChecks (Component& content, juce::StringArray& out)
{
    juce::Array<Component*> kids; for (auto* c : content.getChildren()) if (c->isVisible()) kids.add (c);
    for (int i = 0; i < kids.size(); ++i)
        for (int j = i + 1; j < kids.size(); ++j)
        {
            const auto o = kids[i]->getBounds().getIntersection (kids[j]->getBounds());
            if (o.getWidth() > 2 && o.getHeight() > 2) out.add ("panels overlap: " + juce::String (typeid (*kids[i]).name()) + " / " + juce::String (typeid (*kids[j]).name()) + " " + o.toString());
        }
    const auto area = content.getLocalBounds().reduced (12, 10); int uncovered = 0, total = 0; juce::Rectangle<int> firstGap;
    for (int y = area.getY(); y < area.getBottom(); y += 6)
        for (int x = area.getX() + 40; x < area.getRight() - 40; x += 6)   // skip the logo/preset header strip's corners
        {
            if (y < area.getY() + 40) continue;
            ++total; bool hit = false;
            for (auto* k : kids) if (k->getBounds().expanded (5).contains (x, y)) { hit = true; break; }
            if (! hit) { ++uncovered; if (firstGap.isEmpty()) firstGap = { x, y, 6, 6 }; }
        }
    if (total > 0 && (double) uncovered / total > 0.01) out.add ("empty space: " + juce::String (100.0 * uncovered / total, 1) + "% of the panel area is not covered (first gap near " + firstGap.getPosition().toString() + ")");
    // rows must reach the right edge (within the 12px margin + 4px tolerance)
    int maxRight = 0; for (auto* k : kids) maxRight = std::max (maxRight, k->getRight());
    if (maxRight < content.getWidth() - 16) out.add ("content stops short of the right edge by " + juce::String (content.getWidth() - 12 - maxRight) + "px");
}

inline juce::StringArray run (juce::Component& editor, Component& content, int baseW, int baseH, std::initializer_list<double> scales)
{
    juce::StringArray all;
    for (double sc : scales)
    {
        editor.setSize ((int) (baseW * sc), (int) (baseH * sc));
        juce::StringArray out; walk (content, content, out, "content"); layoutChecks (content, out);
        const auto tag = "[" + juce::String (juce::roundToInt (sc * 100)) + "%] ";
        for (auto& s : out) all.addIfNotAlreadyThere (tag + s);
        const auto sb = content.getBoundsInParent(); (void) sb;
        if (std::abs (content.getTransform().getScaleFactor() * baseW - editor.getWidth()) > 2.0f) all.add (tag + "content does not scale to the window width");
    }
    return all;
}
} // namespace eezy::uiqa
