#include "PsyComponents.h"

std::vector<PsyMiniProcessor::ModInfo> ModKnob::modCache;
bool ModKnob::dragActive = false;

namespace
{
    juce::Point<float> polar (juce::Point<float> c, float ang, float r) { return { c.x + std::sin (ang) * r, c.y - std::cos (ang) * r }; }
    juce::Rectangle<int> cellOf (juce::Rectangle<int> area, int cols, int rows, int c, int r)
    {
        const int w = area.getWidth() / cols, h = area.getHeight() / rows;
        return { area.getX() + c * w, area.getY() + r * h, w, h };
    }
    void screenBox (juce::Graphics& g, juce::Rectangle<float> b)
    {
        g.setColour (Ui::screen);
        g.fillRoundedRectangle (b, 6.0f);
        g.setColour (Ui::cardEdge);
        g.drawRoundedRectangle (b.reduced (0.5f), 6.0f, 1.0f);
    }
    constexpr float knobA0 = 3.14159265f * 1.25f, knobA1 = 3.14159265f * 2.75f;
}

//==============================================================================
juce::Colour Ui::sourceColour (int s)
{
    static const juce::Colour c[] { juce::Colours::grey, juce::Colour (0xffff7a59), juce::Colour (0xffffb347), juce::Colour (0xffffd166),
                                    juce::Colour (0xff4cc9f0), juce::Colour (0xff4895ef), juce::Colour (0xff8f7bff),
                                    juce::Colour (0xfff72585), juce::Colour (0xffd16bd8), juce::Colour (0xff06d6a0), juce::Colour (0xff2ec4b6),
                                    juce::Colour (0xffdcdcdc), juce::Colour (0xffff9f1c),
                                    juce::Colour (0xffc77dff), juce::Colour (0xffb388ff), juce::Colour (0xffe0aaff), juce::Colour (0xff9fa8ff) };
    return c[juce::jlimit (0, 16, s)];
}

juce::Font Ui::font (float size, bool bold) { return juce::Font (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain)); }

void Ui::drawCard (juce::Graphics& g, juce::Rectangle<int> r, const juce::String& title)
{
    const auto f = r.toFloat();
    g.setColour (card);
    g.fillRoundedRectangle (f, 8.0f);
    g.setColour (cardEdge);
    g.drawRoundedRectangle (f.reduced (0.5f), 8.0f, 1.0f);
    if (title.isNotEmpty())
    {
        g.setColour (text);
        g.setFont (font (12.0f));
        g.drawText (title, r.withHeight (26).reduced (12, 0), juce::Justification::centredLeft);
        g.setColour (accent);
        g.fillRoundedRectangle ((float) r.getX() + 12.0f, (float) r.getY() + 22.0f, 18.0f, 2.0f, 1.0f);
    }
}

//==============================================================================
PsyLookAndFeel::PsyLookAndFeel()
{
    setColour (juce::Slider::textBoxTextColourId, Ui::dim);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::Label::textColourId, Ui::text);
    setColour (juce::ComboBox::backgroundColourId, Ui::screen);
    setColour (juce::ComboBox::textColourId, Ui::green);
    setColour (juce::ComboBox::outlineColourId, Ui::cardEdge);
    setColour (juce::ComboBox::arrowColourId, Ui::green);
    setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff15171c));
    setColour (juce::PopupMenu::textColourId, Ui::text);
    setColour (juce::PopupMenu::headerTextColourId, Ui::accent);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, Ui::accent);
    setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::black);
    setColour (juce::TextButton::textColourOffId, Ui::text);
    setColour (juce::TextButton::textColourOnId, juce::Colours::black);
    setColour (juce::AlertWindow::backgroundColourId, Ui::card);
    setColour (juce::AlertWindow::textColourId, Ui::text);
    setColour (juce::TextEditor::backgroundColourId, Ui::screen);
    setColour (juce::TextEditor::textColourId, Ui::green);
    setColour (juce::TooltipWindow::backgroundColourId, juce::Colour (0xff22252d));
    setColour (juce::TooltipWindow::textColourId, Ui::text);
}

juce::Font PsyLookAndFeel::getLabelFont (juce::Label& l) { return Ui::font ((float) juce::jlimit (9, 12, l.getHeight() - 2)); }
juce::Font PsyLookAndFeel::getComboBoxFont (juce::ComboBox& b) { return Ui::font ((float) juce::jlimit (10, 13, b.getHeight() - 9)); }
juce::Font PsyLookAndFeel::getTextButtonFont (juce::TextButton&, int h) { return Ui::font ((float) juce::jlimit (10, 13, h - 10)); }
juce::Font PsyLookAndFeel::getPopupMenuFont() { return Ui::font (13.0f, false); }

void PsyLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s)
{
    const auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (2.0f);
    const float r = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f;
    const auto c = b.getCentre();
    const float alpha = s.isEnabled() ? 1.0f : 0.35f;
    const float ang = a0 + pos * (a1 - a0);

    juce::Path tr;
    tr.addCentredArc (c.x, c.y, r * 0.86f, r * 0.86f, 0.0f, a0, a1, true);
    g.setColour (Ui::track.withAlpha (alpha));
    g.strokePath (tr, juce::PathStrokeType (r * 0.13f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    const bool bip = s.getMinimum() < 0.0 && s.getMaximum() > 0.0;
    const float from = bip ? (a0 + a1) * 0.5f : a0;
    juce::Path va;
    va.addCentredArc (c.x, c.y, r * 0.86f, r * 0.86f, 0.0f, juce::jmin (from, ang), juce::jmax (from, ang), true);
    g.setColour (Ui::accent.withAlpha (alpha));
    g.strokePath (va, juce::PathStrokeType (r * 0.13f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    const float kr = r * 0.6f;
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff343844), c.x, c.y - kr, juce::Colour (0xff1b1d23), c.x, c.y + kr, false));
    g.fillEllipse (c.x - kr, c.y - kr, kr * 2, kr * 2);
    g.setColour (juce::Colour (0xff444a58));
    g.drawEllipse (c.x - kr, c.y - kr, kr * 2, kr * 2, 1.0f);
    g.setColour (Ui::text.withAlpha (alpha));
    g.drawLine ({ polar (c, ang, kr * 0.25f), polar (c, ang, kr * 0.92f) }, juce::jmax (1.8f, r * 0.08f));
}

void PsyLookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float,
                                       juce::Slider::SliderStyle, juce::Slider& s)
{
    auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (1.0f, (float) h * 0.22f);
    g.setColour (Ui::screen);
    g.fillRoundedRectangle (b, 4.0f);
    const float zero = b.getX() + b.getWidth() * (float) ((0.0 - s.getMinimum()) / (s.getMaximum() - s.getMinimum()));
    const float px = juce::jlimit (b.getX(), b.getRight(), pos);
    const auto bar = juce::Rectangle<float>::leftTopRightBottom (juce::jmin (zero, px), b.getY(), juce::jmax (zero, px), b.getBottom());
    const auto col = s.getProperties().contains ("colour") ? juce::Colour ((juce::uint32) (juce::int64) s.getProperties()["colour"]) : Ui::accent;
    g.setColour (col.withAlpha (s.getValue() == 0.0 ? 0.0f : (s.getValue() > 0 ? 0.9f : 0.55f)));
    g.fillRoundedRectangle (bar, 3.0f);
    g.setColour (Ui::dim.withAlpha (0.5f));
    g.drawVerticalLine ((int) zero, b.getY(), b.getBottom());
    g.setColour (Ui::cardEdge);
    g.drawRoundedRectangle (b, 4.0f, 1.0f);
    g.setColour (Ui::text);
    g.setFont (Ui::font (11.0f));
    g.drawText ((s.getValue() > 0 ? "+" : "") + juce::String (juce::roundToInt (s.getValue() * 100.0)) + "%", b, juce::Justification::centred);
}

void PsyLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool hl, bool)
{
    const auto area = b.getLocalBounds().toFloat();
    const auto sw = juce::Rectangle<float> (area.getX() + 2.0f, area.getCentreY() - 8.0f, 30.0f, 16.0f);
    const bool on = b.getToggleState();
    g.setColour (on ? Ui::accent : Ui::track);
    g.fillRoundedRectangle (sw, 8.0f);
    g.setColour (on ? juce::Colours::black.withAlpha (0.8f) : Ui::dim);
    const float kx = on ? sw.getRight() - 14.0f : sw.getX() + 2.0f;
    g.fillEllipse (kx, sw.getY() + 2.0f, 12.0f, 12.0f);
    if (hl) { g.setColour (juce::Colours::white.withAlpha (0.08f)); g.fillRoundedRectangle (sw, 8.0f); }
    g.setColour (on ? Ui::accent : Ui::text.withAlpha (0.8f));
    g.setFont (Ui::font (11.0f));
    g.drawText (b.getButtonText(), area.withTrimmedLeft (38.0f), juce::Justification::centredLeft);
}

void PsyLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool hl, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    const bool on = b.getToggleState();
    g.setColour (on || down ? Ui::accent : (hl ? juce::Colour (0xff2a2e38) : juce::Colour (0xff20232b)));
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour (on ? Ui::accent : Ui::cardEdge);
    g.drawRoundedRectangle (r, 5.0f, 1.0f);
}

void PsyLookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box)
{
    const auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
    g.setColour (Ui::screen);
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour (box.hasKeyboardFocus (false) ? Ui::accent : Ui::cardEdge);
    g.drawRoundedRectangle (r, 5.0f, 1.0f);
    juce::Path arrow;
    const float ax = (float) w - 14.0f, ay = (float) h * 0.5f;
    arrow.addTriangle (ax - 4.0f, ay - 2.0f, ax + 4.0f, ay - 2.0f, ax, ay + 3.0f);
    g.setColour (Ui::green.withAlpha (0.8f));
    g.fillPath (arrow);
}

//==============================================================================
ModKnob::ModKnob (PsyMiniProcessor& p, const juce::String& paramId)
    : dst (Mod::dstOf (paramId)), proc (p), pid (paramId)
{
    setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    setRotaryParameters (knobA0, knobA1, true);
    setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 13);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    if (auto* rp = p.apvts.getParameter (paramId))
        setDoubleClickReturnValue (true, rp->convertFrom0to1 (rp->getDefaultValue()));
    if (dst > 0) setTooltip ("Trascina qui una sorgente di modulazione. Tasto destro: quantita / rimuovi");
}

bool ModKnob::isInterestedInDragSource (const SourceDetails& d)
{
    return dst > 0 && d.description.toString().startsWith ("mod:");
}

void ModKnob::itemDropped (const SourceDetails& d)
{
    hover = false;
    const int src = d.description.toString().fromFirstOccurrenceOf ("mod:", false, false).getIntValue();
    if (proc.addModulation (src, dst, 0.3f) < 0)
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, "PsyMini", "Tutti i 16 slot di modulazione sono occupati.");
    repaint();
}

void ModKnob::paint (juce::Graphics& g)
{
    juce::Slider::paint (g);
    if (dst <= 0) return;
    const auto layout = getLookAndFeel().getSliderLayout (*this);
    const auto b = layout.sliderBounds.toFloat().reduced (2.0f);
    const float r = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f;
    const auto c = b.getCentre();

    if (dragActive)
    {
        g.setColour ((hover ? Ui::green : Ui::green.withAlpha (0.35f)));
        g.drawEllipse (c.x - r - 1.0f, c.y - r - 1.0f, (r + 1.0f) * 2.0f, (r + 1.0f) * 2.0f, hover ? 2.5f : 1.0f);
    }

    const float v = (float) valueToProportionOfLength (getValue());
    int ring = 0;
    for (auto& m : modCache)
    {
        if (m.dst != dst) continue;
        const float to = juce::jlimit (0.0f, 1.0f, v + m.amount);
        const float aFrom = knobA0 + v * (knobA1 - knobA0), aTo = knobA0 + to * (knobA1 - knobA0);
        juce::Path arc;
        const float rr = r * (0.99f + 0.1f * ring);
        arc.addCentredArc (c.x, c.y, rr, rr, 0.0f, juce::jmin (aFrom, aTo), juce::jmax (aFrom, aTo), true);
        g.setColour (Ui::sourceColour (m.src));
        g.strokePath (arc, juce::PathStrokeType (2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        ++ring;
    }
    if (ring > 0)
    {
        g.setColour (Ui::sourceColour (modCache.empty() ? 0 : [this] { for (auto& m : modCache) if (m.dst == dst) return m.src; return 0; }()));
        g.fillEllipse (b.getRight() - 5.0f, b.getY(), 5.0f, 5.0f);
    }
}

void ModKnob::mouseDown (const juce::MouseEvent& e)
{
    if (! e.mods.isPopupMenu() || dst <= 0) { juce::Slider::mouseDown (e); return; }

    juce::PopupMenu menu;
    menu.addSectionHeader (Mod::dstNames()[dst]);
    const auto srcNames = Mod::srcNames();
    const int amounts[] { 100, 75, 50, 30, 15, -15, -30, -50, -75, -100 };
    bool any = false;
    for (auto& m : modCache)
    {
        if (m.dst != dst) continue;
        any = true;
        juce::PopupMenu sub;
        for (int i = 0; i < 10; ++i)
            sub.addItem (1000 + m.slot * 20 + i, (amounts[i] > 0 ? "+" : "") + juce::String (amounts[i]) + "%", true,
                         juce::roundToInt (m.amount * 100.0f) == amounts[i]);
        sub.addSeparator();
        sub.addItem (1000 + m.slot * 20 + 19, "Rimuovi");
        menu.addSubMenu (srcNames[m.src] + "   " + (m.amount > 0 ? "+" : "") + juce::String (juce::roundToInt (m.amount * 100.0f)) + "%", sub);
    }
    if (! any) menu.addItem (1, "Trascina una sorgente da sinistra per modulare", false);
    else { menu.addSeparator(); menu.addItem (2, "Rimuovi tutte"); }

    juce::Component::SafePointer<ModKnob> safe (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [safe, amounts] (int r)
    {
        if (safe == nullptr || r <= 0) return;
        if (r == 2)
        {
            for (auto& m : ModKnob::modCache) if (m.dst == safe->dst) safe->proc.removeModulation (m.slot);
        }
        else if (r >= 1000)
        {
            const int slot = (r - 1000) / 20, i = (r - 1000) % 20;
            if (i == 19) safe->proc.removeModulation (slot);
            else safe->proc.setModAmount (slot, amounts[i] / 100.0f);
        }
        safe->repaint();
    });
}

KnobUnit::KnobUnit (PsyMiniProcessor& p, const juce::String& paramId, const juce::String& text)
    : knob (p, paramId)
{
    label.setText (text, juce::dontSendNotification);
    label.setJustificationType (juce::Justification::centred);
    label.setColour (juce::Label::textColourId, Ui::text.withAlpha (0.85f));
    label.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (label);
    addAndMakeVisible (knob);
    att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (p.apvts, paramId, knob);
}

void KnobUnit::resized()
{
    auto r = getLocalBounds();
    label.setBounds (r.removeFromTop (13));
    knob.setTextBoxStyle (juce::Slider::TextBoxBelow, false, r.getWidth(), 13);
    const int side = juce::jmin (r.getWidth(), r.getHeight() - 13);
    knob.setBounds (r.withSizeKeepingCentre (r.getWidth(), side + 13));
}

ToggleUnit::ToggleUnit (PsyMiniProcessor& p, const juce::String& paramId, const juce::String& t)
{
    setButtonText (t);
    att = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, paramId, *this);
}

ComboUnit::ComboUnit (PsyMiniProcessor& p, const juce::String& paramId, const juce::StringArray& items)
{
    addItemList (items, 1);
    setJustificationType (juce::Justification::centredLeft);
    att = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (p.apvts, paramId, *this);
}

//==============================================================================
ModChip::ModChip (PsyMiniProcessor& p, int s) : src (s), proc (p)
{
    setTooltip ("Trascina su un knob per modulare");
    setMouseCursor (juce::MouseCursor::DraggingHandCursor);
}

void ModChip::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat().reduced (1.0f);
    const auto col = Ui::sourceColour (src);
    g.setColour (isMouseOver() ? juce::Colour (0xff262a33) : juce::Colour (0xff1d2027));
    g.fillRoundedRectangle (b, 6.0f);
    g.setColour (col.withAlpha (0.6f));
    g.drawRoundedRectangle (b, 6.0f, 1.0f);
    const float v = juce::jlimit (0.0f, 1.0f, proc.srcDisplay[src].load());
    g.setColour (col.withAlpha (0.18f));
    g.fillRoundedRectangle (b.withWidth (b.getWidth() * v), 6.0f);
    g.setColour (col);
    g.fillEllipse (b.getX() + 8.0f, b.getCentreY() - 4.0f, 8.0f, 8.0f);
    g.setColour (Ui::text);
    g.setFont (Ui::font (11.5f));
    g.drawText (Mod::srcNames()[src].toUpperCase(), b.withTrimmedLeft (22.0f), juce::Justification::centredLeft);
    // icona trascinamento
    g.setColour (Ui::dim);
    for (int i = 0; i < 3; ++i) g.fillRect (b.getRight() - 12.0f, b.getCentreY() - 4.0f + i * 3.5f, 6.0f, 1.2f);
}

void ModChip::mouseDrag (const juce::MouseEvent& e)
{
    if (e.getDistanceFromDragStart() < 4) return;
    if (auto* c = juce::DragAndDropContainer::findParentDragContainerFor (this))
        if (! c->isDragAndDropActive())
        {
            juce::Image img (juce::Image::ARGB, getWidth(), getHeight(), true);
            juce::Graphics g (img);
            paint (g);
            c->startDragging ("mod:" + juce::String (src), this, juce::ScaledImage (img), true);
        }
}

//==============================================================================
void OscDisplay::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    screenBox (g, b);
    const juce::String pre = "o" + juce::String (osc + 1);
    auto val = [&] (const char* suf) { return proc.apvts.getRawParameterValue (pre + suf)->load(); };
    const int type = (int) val ("_type");
    const auto inner = b.reduced (8.0f, 6.0f).withTrimmedTop (type == 0 ? 0.0f : 22.0f);
    const auto* wt = proc.getTable (osc);

    auto strokeGlow = [&] (const juce::Path& p, juce::Colour c)
    {
        g.setColour (c.withAlpha (0.22f)); g.strokePath (p, juce::PathStrokeType (4.0f));
        g.setColour (c); g.strokePath (p, juce::PathStrokeType (1.5f));
    };

    if (type == 0)
    {
        juce::Path p;
        const int wave = (int) val ("_wave");
        for (int i = 0; i <= 200; ++i)
        {
            const double t = std::fmod (i / 100.0, 1.0);
            const float y = psy::analogOsc (wave, t, 0.0001) * 0.8f;
            const float x = inner.getX() + inner.getWidth() * i / 200.0f;
            if (i == 0) p.startNewSubPath (x, inner.getCentreY() - y * inner.getHeight() * 0.45f);
            else p.lineTo (x, inner.getCentreY() - y * inner.getHeight() * 0.45f);
        }
        strokeGlow (p, Ui::green);
        g.setColour (Ui::dim); g.setFont (Ui::font (10.0f));
        g.drawText ("ANALOG", b.reduced (8.0f, 5.0f).removeFromTop (12.0f), juce::Justification::right);
        return;
    }
    if (wt == nullptr) return;
    constexpr int L = WavetableData::displayLen;

    if (type == 1 || type == 2)
    {
        const WavetableData* t = type == 2 ? proc.spectral[(size_t) osc].table() : wt;
        const float pos = type == 2 ? val ("_specamt") : val ("_pos");
        const int nf = t->numFrames;
        const float fpos = pos * (nf - 1);
        const int f0 = (int) fpos, f1 = juce::jmin (f0 + 1, nf - 1);
        const float fr = fpos - (float) f0;

        auto area = inner;
        if (type == 2)
        {
            auto bars = area.removeFromBottom (area.getHeight() * 0.42f);
            proc.spectral[(size_t) osc].displayMags (pos, mags);
            float mx = 1.0e-6f;
            for (auto m : mags) mx = juce::jmax (mx, m);
            const float bw = bars.getWidth() / 64.0f;
            for (int k = 1; k < 64; ++k)
            {
                const float h = std::sqrt (mags[(size_t) k] / mx) * bars.getHeight();
                g.setColour (Ui::accent.withAlpha (0.4f + 0.6f * (1.0f - k / 64.0f)));
                g.fillRect (bars.getX() + k * bw, bars.getBottom() - h, juce::jmax (1.0f, bw - 1.0f), h);
            }
        }
        else
        {
            // pila 3D dei frame
            const int shown = juce::jmin (nf, 14);
            const float dx = shown > 1 ? area.getWidth() * 0.22f / (shown - 1) : 0.0f, dy = shown > 1 ? area.getHeight() * 0.35f / (shown - 1) : 0.0f;
            const float w = area.getWidth() * 0.78f, h = area.getHeight() * 0.42f;
            for (int k = shown - 1; k >= 0; --k)
            {
                const int f = shown > 1 ? juce::roundToInt ((float) k * (nf - 1) / (shown - 1)) : 0;
                juce::Path p;
                for (int i = 0; i < L; ++i)
                {
                    const float x = area.getX() + dx * k + w * i / (L - 1);
                    const float y = area.getBottom() - h * 0.6f - dy * k - t->displayFrames[(size_t) (f * L + i)] * h * 0.5f;
                    if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
                }
                g.setColour (Ui::green.withAlpha (0.08f + 0.2f * (1.0f - (float) k / shown)));
                g.strokePath (p, juce::PathStrokeType (1.0f));
            }
            const float kp = pos * (shown - 1);
            juce::Path cur;
            for (int i = 0; i < L; ++i)
            {
                const float a = t->displayFrames[(size_t) (f0 * L + i)], c = t->displayFrames[(size_t) (f1 * L + i)];
                const float x = area.getX() + dx * kp + w * i / (L - 1);
                const float y = area.getBottom() - h * 0.6f - dy * kp - (a + (c - a) * fr) * h * 0.5f;
                if (i == 0) cur.startNewSubPath (x, y); else cur.lineTo (x, y);
            }
            strokeGlow (cur, Ui::accent);
            return;
        }
        juce::Path cur;
        for (int i = 0; i < L; ++i)
        {
            const float a = t->displayFrames[(size_t) (f0 * L + i)], c = t->displayFrames[(size_t) (f1 * L + i)];
            const float x = area.getX() + area.getWidth() * i / (L - 1);
            const float y = area.getCentreY() - (a + (c - a) * fr) * area.getHeight() * 0.45f;
            if (i == 0) cur.startNewSubPath (x, y); else cur.lineTo (x, y);
        }
        strokeGlow (cur, Ui::green);
        return;
    }

    // granulare: panoramica sorgente + posizione + spray + grani attivi
    const float pos = val ("_pos"), spray = val ("_gspray");
    const int n = (int) wt->overview.size();
    const float bw = inner.getWidth() / juce::jmax (1, n);
    for (int i = 0; i < n; ++i)
    {
        const float h = wt->overview[(size_t) i] * inner.getHeight() * 0.45f;
        g.setColour (Ui::green.withAlpha (0.35f));
        g.fillRect (inner.getX() + i * bw, inner.getCentreY() - h, juce::jmax (1.0f, bw - 0.5f), h * 2.0f);
    }
    const float sw = spray * (wt->isSample ? 0.25f : 0.3f) * inner.getWidth();
    const float px = inner.getX() + pos * inner.getWidth();
    g.setColour (Ui::accent.withAlpha (0.15f));
    g.fillRect (juce::Rectangle<float>::leftTopRightBottom (juce::jmax (inner.getX(), px - sw), inner.getY(), juce::jmin (inner.getRight(), px + sw), inner.getBottom()));
    g.setColour (Ui::accent);
    g.drawVerticalLine ((int) px, inner.getY(), inner.getBottom());
    for (int gi = 0; gi < psy::maxGrains; ++gi)
    {
        const float gp = proc.grainView[osc][gi].load();
        if (gp < 0.0f) continue;
        const float gx = inner.getX() + gp * inner.getWidth();
        g.setColour (Ui::pink);
        g.fillEllipse (gx - 3.0f, inner.getY() + 4.0f + (gi % 4) * 7.0f, 6.0f, 6.0f);
    }
}

//==============================================================================
OscCard::OscCard (PsyMiniProcessor& p, int k)
    : display (p, k), proc (p), osc (k), pre ("o" + juce::String (k + 1)),
      typeBox (p, pre + "_type", { "Analog", "Wavetable", "Spectral", "Granular" }),
      srcBox (p, pre + "_src", PsyMiniProcessor::tableChoices())
{
    addAndMakeVisible (display);
    addAndMakeVisible (typeBox);
    addAndMakeVisible (srcBox);
    addAndMakeVisible (loadButton);
    const std::pair<const char*, const char*> defs[] {
        { "_level", "LEVEL" }, { "_oct", "OCT" }, { "_semi", "SEMI" }, { "_pan", "PAN" }, { "_fine", "FINE" }, { "_wave", "WAVE" },
        { "_pos", "POSITION" }, { "_warp", "WARP" }, { "_warpamt", "AMOUNT" }, { "_spec", "MODE" }, { "_specamt", "AMOUNT" },
        { "_uni", "UNISON" }, { "_unidet", "DETUNE" }, { "_spread", "SPREAD" },
        { "_gsize", "SIZE" }, { "_gdens", "DENSITY" }, { "_gspray", "SPRAY" }, { "_gjit", "JITTER" } };
    for (auto& d : defs)
    {
        auto u = std::make_unique<KnobUnit> (p, pre + d.first, d.second);
        addChildComponent (*u);
        units[d.first] = std::move (u);
    }
    loadButton.onClick = [this]
    {
        chooser = std::make_unique<juce::FileChooser> ("Carica wavetable o sample (.wav)", juce::File(), "*.wav;*.aif;*.aiff");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this] (const juce::FileChooser& fc)
        {
            const auto f = fc.getResult();
            if (! f.existsAsFile()) return;
            juce::String err;
            if (proc.loadUserWavetable (osc, f, err))
            {
                if (auto* prm = proc.apvts.getParameter (pre + "_src"))
                    prm->setValueNotifyingHost (prm->convertTo0to1 ((float) (PsyMiniProcessor::tableChoices().size() - 1)));
                if (auto* lev = proc.apvts.getParameter (pre + "_level"))
                    if (lev->getValue() < 0.01f) lev->setValueNotifyingHost (0.8f);
            }
            else juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "PsyMini", err);
        });
    };
}

void OscCard::paint (juce::Graphics& g)
{
    Ui::drawCard (g, getLocalBounds(), "OSC " + juce::String (osc + 1));
}

void OscCard::refresh()
{
    const int t = (int) proc.apvts.getRawParameterValue (pre + "_type")->load();
    if (t != lastType) resized();
}

void OscCard::resized()
{
    lastType = (int) proc.apvts.getRawParameterValue (pre + "_type")->load();
    auto r = getLocalBounds().reduced (10, 6);
    auto head = r.removeFromTop (24);
    typeBox.setBounds (head.removeFromRight (130).reduced (0, 1));
    r.removeFromTop (4);
    auto disp = r.removeFromTop (100);
    display.setBounds (disp);
    srcBox.setVisible (lastType != 0);
    loadButton.setVisible (lastType != 0);
    if (lastType != 0)
    {
        auto top = disp.reduced (6, 4).removeFromTop (20);
        loadButton.setBounds (top.removeFromRight (50));
        top.removeFromRight (4);
        srcBox.setBounds (top.removeFromLeft (juce::jmin (180, top.getWidth())));
    }
    r.removeFromTop (6);

    static const char* layouts[4][2][4] {
        { { "_wave", "_fine", "_uni", "_unidet" }, { "_spread", "", "", "" } },
        { { "_pos", "_warp", "_warpamt", "_fine" }, { "_uni", "_unidet", "_spread", "" } },
        { { "_pos", "_spec", "_specamt", "_fine" }, { "_uni", "_unidet", "_spread", "" } },
        { { "_pos", "_gsize", "_gdens", "_gspray" }, { "_gjit", "_spread", "_fine", "" } } };
    for (auto& u : units) u.second->setVisible (false);
    const char* row0[4] { "_level", "_oct", "_semi", "_pan" };
    for (int c = 0; c < 4; ++c) { auto& u = *units.at (row0[c]); u.setVisible (true); u.setBounds (cellOf (r, 4, 3, c, 0)); }
    for (int row = 0; row < 2; ++row)
        for (int c = 0; c < 4; ++c)
        {
            const char* id = layouts[lastType][row][c];
            if (*id == 0) continue;
            auto& u = *units.at (id);
            u.setVisible (true);
            u.setBounds (cellOf (r, 4, 3, c, row + 1));
        }
}

//==============================================================================
void EnvView::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    screenBox (g, b);
    const juce::String pre = "e" + juce::String (index + 1);
    auto v = [&] (const char* s) { return proc.apvts.getRawParameterValue (pre + s)->load(); };
    const float a = v ("a"), d = v ("d"), s = v ("s"), r = v ("r");
    auto ip = b.reduced (10.0f, 8.0f);
    auto tx = [] (float t) { return std::sqrt (juce::jlimit (0.0f, 10.0f, t) / 10.0f); };
    const float wa = tx (a), wd = tx (d), wr = tx (r), hold = 0.25f;
    const float total = wa + wd + hold + wr + 1.0e-4f;
    const float sx = ip.getWidth() / total;
    juce::Path p;
    const float x0 = ip.getX(), yb = ip.getBottom(), yt = ip.getY();
    p.startNewSubPath (x0, yb);
    p.lineTo (x0 + wa * sx, yt);
    const float ys = yb - s * ip.getHeight();
    p.quadraticTo (x0 + wa * sx + wd * sx * 0.2f, ys, x0 + (wa + wd) * sx, ys);
    p.lineTo (x0 + (wa + wd + hold) * sx, ys);
    p.quadraticTo (x0 + (wa + wd + hold) * sx + wr * sx * 0.2f, yb, x0 + total * sx, yb);
    juce::Path fill (p);
    fill.lineTo (x0, yb); fill.closeSubPath();
    const auto col = Ui::sourceColour (Mod::Env1 + index);
    g.setColour (col.withAlpha (0.12f)); g.fillPath (fill);
    g.setColour (col); g.strokePath (p, juce::PathStrokeType (1.8f));
    const float live = proc.srcDisplay[Mod::Env1 + index].load();
    g.setColour (col.withAlpha (0.8f));
    g.fillRect (ip.getRight() - 4.0f, yb - live * ip.getHeight(), 4.0f, live * ip.getHeight());
}

EnvCard::EnvCard (PsyMiniProcessor& p) : view (p), proc (p)
{
    const char* names[3] { "AMP", "FILTER", "ENV 3" };
    for (int i = 0; i < 3; ++i)
    {
        tabs[i].setButtonText (names[i]);
        tabs[i].setClickingTogglesState (true);
        tabs[i].setRadioGroupId (8001);
        tabs[i].onClick = [this, i] { select (i); };
        addAndMakeVisible (tabs[i]);
        for (auto s : { "a", "d", "s", "r" })
        {
            const juce::String id = "e" + juce::String (i + 1) + s;
            const juce::String lbl = juce::String (s) == "a" ? "ATTACK" : juce::String (s) == "d" ? "DECAY" : juce::String (s) == "s" ? "SUSTAIN" : "RELEASE";
            units.push_back (std::make_unique<KnobUnit> (p, id, lbl));
            addChildComponent (*units.back());
        }
    }
    addAndMakeVisible (view);
    select (0);
}

void EnvCard::select (int i)
{
    sel = i;
    view.index = i;
    for (int t = 0; t < 3; ++t) tabs[t].setToggleState (t == i, juce::dontSendNotification);
    for (size_t u = 0; u < units.size(); ++u) units[u]->setVisible ((int) u / 4 == i);
    view.repaint();
}

void EnvCard::paint (juce::Graphics& g) { Ui::drawCard (g, getLocalBounds(), "ENVELOPES"); }

void EnvCard::resized()
{
    auto r = getLocalBounds().reduced (10, 6);
    auto head = r.removeFromTop (24);
    for (int t = 2; t >= 0; --t) { tabs[t].setBounds (head.removeFromRight (64).reduced (2, 1)); }
    r.removeFromTop (4);
    view.setBounds (r.removeFromTop (r.getHeight() - 82));
    r.removeFromTop (4);
    for (size_t u = 0; u < units.size(); ++u) units[u]->setBounds (cellOf (r, 4, 1, (int) u % 4, 0));
}

//==============================================================================
juce::Point<float> LfoEditor::toScreen (juce::Point<float> p) const
{
    const auto a = plot();
    return { a.getX() + p.x * a.getWidth(), a.getBottom() - p.y * a.getHeight() };
}
juce::Point<float> LfoEditor::fromScreen (juce::Point<float> s) const
{
    const auto a = plot();
    return { juce::jlimit (0.0f, 1.0f, (s.x - a.getX()) / a.getWidth()), juce::jlimit (0.0f, 1.0f, (a.getBottom() - s.y) / a.getHeight()) };
}
int LfoEditor::hit (juce::Point<float> s) const
{
    const auto& pts = proc.lfoShapes[(size_t) index].points;
    for (int i = 0; i < (int) pts.size(); ++i)
        if (toScreen (pts[(size_t) i]).getDistanceFrom (s) < 7.0f) return i;
    return -1;
}

void LfoEditor::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    screenBox (g, b);
    const auto a = plot();
    const auto col = Ui::sourceColour (Mod::Lfo1 + index);
    const int type = (int) proc.apvts.getRawParameterValue ("l" + juce::String (index + 1) + "_type")->load();
    const bool step = proc.apvts.getRawParameterValue ("l" + juce::String (index + 1) + "_step")->load() > 0.5f;

    g.setColour (Ui::green.withAlpha (0.06f));
    const int gx = grid > 0 ? grid : 8;
    for (int i = 1; i < gx; ++i) g.drawVerticalLine ((int) (a.getX() + a.getWidth() * i / gx), a.getY(), a.getBottom());
    for (int i = 1; i < 4; ++i) g.drawHorizontalLine ((int) (a.getY() + a.getHeight() * i / 4), a.getX(), a.getRight());

    if (type != 0)
    {
        g.setColour (col);
        g.setFont (Ui::font (14.0f));
        g.drawText (type == 1 ? "SAMPLE & HOLD RANDOM" : "SMOOTH RANDOM", a, juce::Justification::centred);
    }
    else
    {
        const float* t = proc.lfoShapes[(size_t) index].table (step);
        juce::Path p;
        for (int i = 0; i < 256; ++i)
        {
            const auto s = toScreen ({ i / 255.0f, t[i] });
            if (i == 0) p.startNewSubPath (s); else p.lineTo (s);
        }
        juce::Path fill (p);
        fill.lineTo (a.getRight(), a.getBottom()); fill.lineTo (a.getX(), a.getBottom()); fill.closeSubPath();
        g.setColour (col.withAlpha (0.12f)); g.fillPath (fill);
        g.setColour (col); g.strokePath (p, juce::PathStrokeType (1.8f));
        for (auto& pt : proc.lfoShapes[(size_t) index].points)
        {
            const auto s = toScreen (pt);
            g.setColour (Ui::bg); g.fillEllipse (s.x - 4.0f, s.y - 4.0f, 8.0f, 8.0f);
            g.setColour (col); g.drawEllipse (s.x - 4.0f, s.y - 4.0f, 8.0f, 8.0f, 1.5f);
        }
    }
    const float ph = proc.lfoPhase[index].load();
    g.setColour (Ui::text.withAlpha (0.5f));
    g.drawVerticalLine ((int) (a.getX() + ph * a.getWidth()), a.getY(), a.getBottom());
    const float v = proc.srcDisplay[Mod::Lfo1 + index].load();
    g.setColour (Ui::text);
    g.fillEllipse (a.getX() + ph * a.getWidth() - 3.0f, a.getBottom() - v * a.getHeight() - 3.0f, 6.0f, 6.0f);
}

void LfoEditor::mouseDown (const juce::MouseEvent& e)
{
    auto pts = proc.lfoShapes[(size_t) index].points;
    const int h = hit (e.position);
    if (e.mods.isPopupMenu())
    {
        if (h > 0 && h < (int) pts.size() - 1) { pts.erase (pts.begin() + h); proc.lfoShapes[(size_t) index].setPoints (pts); repaint(); }
        return;
    }
    if (h >= 0) { dragIndex = h; return; }
    auto np = fromScreen (e.position);
    if (grid > 0) np.x = std::round (np.x * grid) / grid;
    pts.push_back (np);
    std::sort (pts.begin(), pts.end(), [] (auto& a, auto& b) { return a.x < b.x; });
    proc.lfoShapes[(size_t) index].setPoints (pts);
    dragIndex = hit (toScreen (np));
    repaint();
}

void LfoEditor::mouseDrag (const juce::MouseEvent& e)
{
    if (dragIndex < 0) return;
    auto pts = proc.lfoShapes[(size_t) index].points;
    if (dragIndex >= (int) pts.size()) return;
    auto np = fromScreen (e.position);
    if (grid > 0) np.x = std::round (np.x * grid) / grid;
    if (e.mods.isShiftDown()) np.y = std::round (np.y * 8.0f) / 8.0f;
    const bool endpoint = dragIndex == 0 || dragIndex == (int) pts.size() - 1;
    if (endpoint) np.x = pts[(size_t) dragIndex].x;
    else np.x = juce::jlimit (pts[(size_t) dragIndex - 1].x, pts[(size_t) dragIndex + 1].x, np.x);
    pts[(size_t) dragIndex] = np;
    // gli estremi restano agganciati per un loop continuo
    if (dragIndex == 0) pts.back().y = np.y;
    if (dragIndex == (int) pts.size() - 1) pts.front().y = np.y;
    auto& sh = proc.lfoShapes[(size_t) index];
    sh.points = pts;
    sh.setPoints (pts);
    repaint();
}

void LfoEditor::mouseDoubleClick (const juce::MouseEvent& e)
{
    auto pts = proc.lfoShapes[(size_t) index].points;
    const int h = hit (e.position);
    if (h > 0 && h < (int) pts.size() - 1) { pts.erase (pts.begin() + h); proc.lfoShapes[(size_t) index].setPoints (pts); repaint(); }
}

LfoCard::LfoCard (PsyMiniProcessor& p) : editor (p), proc (p)
{
    for (int i = 0; i < 3; ++i)
    {
        tabs[i].setButtonText ("LFO " + juce::String (i + 1));
        tabs[i].setClickingTogglesState (true);
        tabs[i].setRadioGroupId (8002);
        tabs[i].onClick = [this, i] { select (i); };
        addAndMakeVisible (tabs[i]);
        const juce::String pre = "l" + juce::String (i + 1);
        for (auto d : { std::pair<const char*, const char*> { "_type", "TYPE" }, { "_rate", "RATE" }, { "_div", "RATE" }, { "_mode", "MODE" } })
        {
            units.push_back (std::make_unique<KnobUnit> (p, pre + d.first, d.second));
            addChildComponent (*units.back());
        }
        toggles.push_back (std::make_unique<ToggleUnit> (p, pre + "_sync", "SYNC"));
        addChildComponent (*toggles.back());
        toggles.push_back (std::make_unique<ToggleUnit> (p, pre + "_step", "STEP"));
        addChildComponent (*toggles.back());
    }
    const char* sh[6] { "SIN", "TRI", "SAW", "SQR", "GATE", "RND" };
    for (int s = 0; s < 6; ++s)
    {
        shapes[s].setButtonText (sh[s]);
        shapes[s].onClick = [this, s] { proc.lfoShapes[(size_t) sel].setPoints (PsyMiniProcessor::shapePreset (s)); editor.repaint(); };
        addAndMakeVisible (shapes[s]);
    }
    gridBox.addItemList ({ "Grid Off", "Grid 4", "Grid 8", "Grid 16", "Grid 32" }, 1);
    gridBox.setSelectedId (4, juce::dontSendNotification);
    gridBox.onChange = [this] { const int g[] { 0, 4, 8, 16, 32 }; editor.grid = g[juce::jlimit (0, 4, gridBox.getSelectedId() - 1)]; editor.repaint(); };
    addAndMakeVisible (gridBox);
    addAndMakeVisible (editor);
    select (0);
}

void LfoCard::select (int i)
{
    sel = i;
    editor.index = i;
    for (int t = 0; t < 3; ++t) tabs[t].setToggleState (t == i, juce::dontSendNotification);
    refresh();
    resized();
    editor.repaint();
}

void LfoCard::refresh()
{
    const bool sync = proc.apvts.getRawParameterValue ("l" + juce::String (sel + 1) + "_sync")->load() > 0.5f;
    for (size_t u = 0; u < units.size(); ++u)
    {
        const int lfo = (int) u / 4, which = (int) u % 4;
        bool vis = lfo == sel;
        if (which == 1) vis = vis && ! sync;
        if (which == 2) vis = vis && sync;
        units[u]->setVisible (vis);
    }
    for (size_t t = 0; t < toggles.size(); ++t) toggles[t]->setVisible ((int) t / 2 == sel);
}

void LfoCard::paint (juce::Graphics& g) { Ui::drawCard (g, getLocalBounds(), "LFO  (disegna: click = punto, tasto destro = elimina, Shift = snap Y)"); }

void LfoCard::resized()
{
    auto r = getLocalBounds().reduced (10, 6);
    auto head = r.removeFromTop (24);
    juce::ignoreUnused (head);
    auto tabsRow = r.removeFromTop (24);
    for (int t = 0; t < 3; ++t) tabs[t].setBounds (tabsRow.removeFromLeft (62).reduced (2, 1));
    tabsRow.removeFromLeft (6);
    gridBox.setBounds (tabsRow.removeFromRight (90).reduced (0, 1));
    tabsRow.removeFromRight (6);
    for (int s = 5; s >= 0; --s) shapes[s].setBounds (tabsRow.removeFromRight (40).reduced (1, 1));
    r.removeFromTop (4);
    auto bottom = r.removeFromBottom (72);
    editor.setBounds (r);
    // controlli
    auto cell = [&] (int c) { return cellOf (bottom, 5, 1, c, 0); };
    for (size_t u = 0; u < units.size(); ++u)
    {
        const int which = (int) u % 4;
        units[u]->setBounds (cell (which == 0 ? 0 : (which == 3 ? 2 : 1)));
    }
    for (size_t t = 0; t < toggles.size(); ++t)
    {
        auto c = (t % 2 == 0) ? cell (3) : cell (4);
        toggles[t]->setBounds (c.withSizeKeepingCentre (c.getWidth(), 24));
    }
}

//==============================================================================
void ScopeView::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    screenBox (g, b);
    auto left = b.removeFromLeft (b.getWidth() * 0.55f).reduced (6.0f);
    auto right = b.reduced (6.0f);

    const int total = (int) buf.size();
    proc.scope.copyLatest (buf.data(), total);
    const double sr = proc.getSampleRate() > 0 ? proc.getSampleRate() : 44100.0;
    const double period = sr / juce::jmax (20.0f, proc.displayFreq.load());
    const int win = juce::jlimit (128, total / 2, (int) (period * 2.0));
    int start = total - win - 1;
    const int limit = juce::jmax (1, start - (int) (period * 2.0) - 2);
    for (int i = start; i > limit; --i)
        if (buf[(size_t) (i - 1)] <= 0.0f && buf[(size_t) i] > 0.0f) { start = i; break; }
    float peak = 0.05f;
    for (int i = 0; i < win; ++i) peak = juce::jmax (peak, std::abs (buf[(size_t) (start + i)]));
    const float scale = juce::jmin (1.0f / peak, 4.0f) * 0.45f;
    juce::Path p;
    for (int i = 0; i < win; ++i)
    {
        const float px = left.getX() + left.getWidth() * (float) i / (win - 1);
        const float py = left.getCentreY() - buf[(size_t) (start + i)] * left.getHeight() * scale;
        if (i == 0) p.startNewSubPath (px, py); else p.lineTo (px, py);
    }
    g.setColour (Ui::green.withAlpha (0.22f)); g.strokePath (p, juce::PathStrokeType (4.0f));
    g.setColour (Ui::green); g.strokePath (p, juce::PathStrokeType (1.4f));

    proc.scope.copyPeaks (peaks.data());
    const int n = (int) peaks.size();
    const float bw = right.getWidth() / (float) n;
    for (int i = 0; i < n; ++i)
    {
        const float v = juce::jmin (1.0f, peaks[(size_t) i]);
        const float hh = v * right.getHeight() * 0.48f;
        g.setColour (Ui::accent.interpolatedWith (juce::Colours::red, juce::jmax (0.0f, v - 0.8f) * 5.0f).withAlpha (0.3f + 0.7f * (float) i / n));
        g.fillRect (right.getX() + i * bw, right.getCentreY() - hh, juce::jmax (1.0f, bw), hh * 2.0f);
    }
    g.setFont (Ui::font (9.5f));
    g.setColour (Ui::green.withAlpha (0.8f));
    g.drawText ("SCOPE  " + juce::String (proc.displayFreq.load(), 1) + " Hz", left.removeFromTop (11.0f), juce::Justification::left);
    g.setColour (Ui::accent.withAlpha (0.8f));
    g.drawText ("WAVEFORM", right.removeFromTop (11.0f), juce::Justification::left);
}

//==============================================================================
juce::Rectangle<float> StepEditor::rowArea (int row) const
{
    auto b = getLocalBounds().toFloat().reduced (6.0f);
    const float H = b.getHeight();
    const float hNote = H * 0.44f, hTog = 22.0f, hBar = (H - hNote - 3 * hTog - 20.0f) * 0.5f;
    float y = b.getY();
    const float heights[6] { hNote, hTog, hTog, hTog, hBar, hBar };
    for (int r = 0; r < row; ++r) y += heights[r] + 4.0f;
    return { b.getX() + labelW, y, b.getWidth() - labelW, heights[row] };
}

int StepEditor::rowAt (float y) const
{
    for (int r = 0; r < 6; ++r)
    {
        const auto a = rowArea (r);
        if (y >= a.getY() - 2 && y <= a.getBottom() + 2) return r;
    }
    return NoRow;
}

int StepEditor::stepAt (float x) const
{
    const auto a = rowArea (0);
    return juce::jlimit (0, 15, (int) ((x - a.getX()) / (a.getWidth() / 16.0f)));
}

void StepEditor::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    screenBox (g, b);
    const int len = (int) proc.apvts.getRawParameterValue ("seq_len")->load();
    const int cur = proc.currentStep.load();
    const int root = (int) proc.apvts.getRawParameterValue ("scale_root")->load();
    const int scale = (int) proc.apvts.getRawParameterValue ("scale_type")->load();
    const char* labels[6] { "NOTE", "GATE", "ACCENT", "SLIDE", "PROB", "MOD LANE" };
    for (int r = 0; r < 6; ++r)
    {
        const auto a = rowArea (r);
        g.setColour (Ui::text.withAlpha (0.8f));
        g.setFont (Ui::font (11.0f));
        g.drawText (labels[r], juce::Rectangle<float> (b.getX() + 10.0f, a.getY(), labelW - 14.0f, juce::jmin (a.getHeight(), 22.0f)), juce::Justification::centredLeft);
        const float cw = a.getWidth() / 16.0f;
        for (int i = 0; i < 16; ++i)
        {
            auto& st = proc.steps[(size_t) i];
            const auto c = juce::Rectangle<float> (a.getX() + i * cw, a.getY(), cw, a.getHeight()).reduced (2.0f, 0.0f);
            const float dim = i < len ? 1.0f : 0.25f;
            g.setColour ((i / 4) % 2 == 0 ? juce::Colour (0xff121a16) : juce::Colour (0xff0e1512));
            g.fillRoundedRectangle (c, 3.0f);
            if (i == cur) { g.setColour (Ui::accent.withAlpha (0.18f)); g.fillRoundedRectangle (c, 3.0f); }
            switch (r)
            {
                case NoteRow:
                {
                    const int deg = st.degree.load();
                    const float mid = c.getCentreY();
                    const float yv = mid - (float) deg / 14.0f * (c.getHeight() * 0.5f - 14.0f);
                    g.setColour (Ui::cardEdge);
                    g.drawHorizontalLine ((int) mid, c.getX(), c.getRight());
                    g.setColour ((st.gate.load() ? Ui::green : Ui::text.withAlpha (0.3f)).withAlpha (dim));
                    g.fillRect (juce::Rectangle<float>::leftTopRightBottom (c.getX() + 3, juce::jmin (mid, yv), c.getRight() - 3, juce::jmax (mid, yv) + 1));
                    g.fillRect (c.getX() + 1, yv - 2.0f, c.getWidth() - 2, 4.0f);
                    g.setFont (Ui::font (10.0f));
                    g.setColour (Ui::text.withAlpha (0.8f * dim));
                    g.drawText ((deg > 0 ? "+" : "") + juce::String (deg), c.withHeight (14.0f), juce::Justification::centred);
                    const int note = Scales::noteOfDegree (Scales::degreeOf (root + 36, root, scale) + deg, root, scale);
                    g.setColour (Ui::accent.withAlpha (0.9f * dim));
                    g.drawText (Scales::noteName (note), c.withTrimmedTop (c.getHeight() - 14.0f), juce::Justification::centred);
                    break;
                }
                case GateRow: case AccentRow: case TieRow:
                {
                    const int v = r == GateRow ? st.gate.load() : (r == AccentRow ? st.accent.load() : st.tie.load());
                    const juce::Colour col = r == GateRow ? Ui::green : (r == AccentRow ? Ui::accent : Ui::pink);
                    g.setColour (v ? col.withAlpha (dim) : Ui::track.withAlpha (dim));
                    g.fillRoundedRectangle (c.reduced (3.0f, 4.0f), 3.0f);
                    break;
                }
                default:
                {
                    const float v = r == ProbRow ? st.prob.load() : st.lane.load();
                    g.setColour ((r == ProbRow ? Ui::text : Ui::sourceColour (Mod::SeqLane)).withAlpha (0.75f * dim));
                    g.fillRect (c.withTrimmedTop (c.getHeight() * (1.0f - v)).reduced (3.0f, 0.0f));
                    break;
                }
            }
        }
    }
}

void StepEditor::edit (const juce::MouseEvent& e, bool first)
{
    if (first) dragRow = rowAt ((float) e.y);
    if (dragRow == NoRow) return;
    const int i = stepAt ((float) e.x);
    auto& st = proc.steps[(size_t) i];
    const auto a = rowArea (dragRow);
    switch (dragRow)
    {
        case NoteRow:
        {
            if (e.mods.isPopupMenu()) { st.degree = 0; break; }
            const float rel = (a.getCentreY() - (float) e.y) / (a.getHeight() * 0.5f - 14.0f);
            st.degree = juce::jlimit (-14, 14, juce::roundToInt (rel * 14.0f));
            if (first) st.gate = 1;
            break;
        }
        case GateRow: case AccentRow: case TieRow:
        {
            auto& v = dragRow == GateRow ? st.gate : (dragRow == AccentRow ? st.accent : st.tie);
            if (first) paintValue = v.load() ? 0 : 1;
            v = paintValue;
            break;
        }
        default:
        {
            const float val = juce::jlimit (0.0f, 1.0f, (a.getBottom() - (float) e.y) / a.getHeight());
            (dragRow == ProbRow ? st.prob : st.lane) = val;
            break;
        }
    }
    repaint();
}

void StepEditor::mouseDown (const juce::MouseEvent& e) { edit (e, true); }
void StepEditor::mouseDrag (const juce::MouseEvent& e) { edit (e, false); }
