#include "PsyMiniEditor.h"

namespace
{
    juce::Rectangle<int> cellOf (juce::Rectangle<int> area, int cols, int rows, int c, int r)
    {
        const int w = area.getWidth() / cols, h = area.getHeight() / rows;
        return { area.getX() + c * w, area.getY() + r * h, w, h };
    }
    constexpr int W = 1240, H = 784;
    constexpr int mainX = 144, mainW = W - mainX - 12;
}

PsyMiniEditor::PsyMiniEditor (PsyMiniProcessor& p)
    : AudioProcessorEditor (&p), proc (p), envCard (p), lfoCard (p), scope (p), stepEditor (p)
{
    setLookAndFeel (&lnf);

    // header
    const char* tabNames[4] { "VOICE", "MATRIX", "SEQ", "FX" };
    for (int t = 0; t < 4; ++t)
    {
        tabs[t].setButtonText (tabNames[t]);
        tabs[t].setClickingTogglesState (true);
        tabs[t].setRadioGroupId (4711);
        tabs[t].onClick = [this, t] { setPage (t); };
        own (-1, tabs[t]);
    }
    presetBox.setJustificationType (juce::Justification::centredLeft);
    presetBox.onChange = [this]
    {
        const int idx = presetBox.getSelectedId() - 1;
        if (idx >= 0 && idx != proc.currentPreset) proc.loadPreset (idx);
    };
    own (-1, presetBox);
    prevPreset.onClick = [this] { proc.loadPreset (juce::jmax (0, proc.currentPreset - 1)); };
    nextPreset.onClick = [this] { proc.loadPreset (juce::jmin (proc.getPresetNames().size() - 1, proc.currentPreset + 1)); };
    savePreset.onClick = [this]
    {
        auto* w = new juce::AlertWindow ("Salva preset", "Nome del preset:", juce::MessageBoxIconType::NoIcon, this);
        w->addTextEditor ("name", "My Preset");
        w->addButton ("Salva", 1, juce::KeyPress (juce::KeyPress::returnKey));
        w->addButton ("Annulla", 0, juce::KeyPress (juce::KeyPress::escapeKey));
        w->enterModalState (true, juce::ModalCallbackFunction::create ([this, w] (int r)
        {
            if (r == 1) proc.saveUserPreset (w->getTextEditorContents ("name"));
            refreshPresetBox();
        }), true);
    };
    own (-1, prevPreset); own (-1, nextPreset); own (-1, savePreset);

    // sorgenti di modulazione (sempre visibili)
    for (int s = 1; s < Mod::NumSrc; ++s)
    {
        chips.push_back (std::make_unique<ModChip> (p, s));
        own (-1, *chips.back());
    }

    // VOICE
    for (int k = 0; k < 3; ++k) { oscCards[k] = std::make_unique<OscCard> (p, k); own (0, *oscCards[k]); }
    own (0, envCard);
    own (0, lfoCard);
    for (auto d : { std::pair<const char*, const char*> { "flt_type", "TYPE" }, { "cutoff", "CUTOFF" }, { "reso", "RESO" },
                    { "contour", "ENV AMT" }, { "kbd", "KEY TRK" }, { "drive", "DRIVE" } })
        knob (0, d.first, d.second);

    // MATRIX
    for (int s = 0; s < Mod::numSlots; ++s)
    {
        const juce::String pre = "mm" + juce::String (s + 1);
        mmSrc.push_back (std::make_unique<ComboUnit> (p, pre + "_src", Mod::srcNames()));
        mmDst.push_back (std::make_unique<ComboUnit> (p, pre + "_dst", Mod::dstNames()));
        auto sl = std::make_unique<juce::Slider> (juce::Slider::LinearHorizontal, juce::Slider::NoTextBox);
        sl->setDoubleClickReturnValue (true, 0.0);
        mmAtt.push_back (std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (p.apvts, pre + "_amt", *sl));
        mmAmt.push_back (std::move (sl));
        auto del = std::make_unique<juce::TextButton> ("X");
        del->onClick = [this, s] { proc.removeModulation (s); };
        mmDel.push_back (std::move (del));
        own (1, *mmSrc.back()); own (1, *mmDst.back()); own (1, *mmAmt.back()); own (1, *mmDel.back());
    }

    // SEQ
    for (auto d : { std::pair<const char*, const char*> { "seq_mode", "MODE" }, { "seq_rate", "RATE" }, { "seq_len", "LENGTH" },
                    { "seq_gate", "GATE" }, { "seq_swing", "SWING" }, { "arp_dir", "DIRECTION" }, { "arp_oct", "OCTAVES" },
                    { "scale_root", "ROOT" }, { "gen_density", "DENSITY" }, { "gen_range", "RANGE" }, { "gen_mutate", "MUTATION" } })
        knob (2, d.first, d.second);
    toggle (2, "seq_latch", "LATCH");
    toggle (2, "scale_lock", "KEY LOCK");
    {
        auto c = std::make_unique<ComboUnit> (p, "scale_type", Scales::names());
        own (2, *c);
        c->setComponentID ("scale_type");
        owned.push_back (std::move (c));
    }
    own (2, stepEditor);
    rndAll.onClick    = [this] { proc.randomizePattern (false); };
    rndNotes.onClick  = [this] { proc.randomizePattern (true); };
    mutateBtn.onClick = [this] { proc.mutatePattern (0.3f); };
    shiftL.onClick    = [this] { proc.shiftPattern (-1); };
    shiftR.onClick    = [this] { proc.shiftPattern (1); };
    clearBtn.onClick  = [this] { proc.clearPattern(); };
    for (auto* b : { &rndAll, &rndNotes, &mutateBtn, &shiftL, &shiftR, &clearBtn }) own (2, *b);

    // FX
    toggle (3, "fx_dist_on", "ON"); knob (3, "fx_dist_type", "TYPE"); knob (3, "fx_dist_drive", "DRIVE"); knob (3, "fx_dist_mix", "MIX");
    toggle (3, "fx_cho_on", "ON");  knob (3, "fx_cho_rate", "RATE");  knob (3, "fx_cho_depth", "DEPTH"); knob (3, "fx_cho_mix", "MIX");
    toggle (3, "fx_pha_on", "ON");  knob (3, "fx_pha_rate", "RATE");  knob (3, "fx_pha_depth", "DEPTH"); knob (3, "fx_pha_fb", "FEEDBACK"); knob (3, "fx_pha_mix", "MIX");
    toggle (3, "fx_dly_on", "ON");  knob (3, "fx_dly_div", "TIME");   knob (3, "fx_dly_fb", "FEEDBACK"); knob (3, "fx_dly_tone", "TONE"); knob (3, "fx_dly_mix", "MIX");
    toggle (3, "fx_dly_ping", "PING PONG");
    toggle (3, "fx_rev_on", "ON");  knob (3, "fx_rev_size", "SIZE");  knob (3, "fx_rev_damp", "DAMP"); knob (3, "fx_rev_width", "WIDTH"); knob (3, "fx_rev_mix", "MIX");

    // striscia inferiore
    for (int m = 1; m <= 4; ++m) knob (-1, "macro" + juce::String (m), "MACRO " + juce::String (m));
    for (auto d : { std::pair<const char*, const char*> { "mode", "VOICE" }, { "glide", "GLIDE" }, { "bend", "BEND" },
                    { "vel", "VELOCITY" }, { "noise", "NOISE" }, { "master", "VOLUME" } })
        knob (-1, d.first, d.second);
    own (-1, scope);

    updateModCache (true);
    refreshPresetBox();
    setSize (W, H);
    setPage (0);
    startTimerHz (30);
}

PsyMiniEditor::~PsyMiniEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void PsyMiniEditor::own (int pg, juce::Component& c)
{
    addAndMakeVisible (c);
    pageComps.push_back ({ pg, &c });
}

KnobUnit& PsyMiniEditor::knob (int pg, const juce::String& id, const juce::String& label)
{
    auto k = std::make_unique<KnobUnit> (proc, id, label);
    own (pg, *k);
    auto& ref = *k;
    knobs[id] = std::move (k);
    return ref;
}

ToggleUnit& PsyMiniEditor::toggle (int pg, const juce::String& id, const juce::String& label)
{
    auto t = std::make_unique<ToggleUnit> (proc, id, label);
    own (pg, *t);
    auto& ref = *t;
    toggles[id] = std::move (t);
    return ref;
}

void PsyMiniEditor::setPage (int pg)
{
    page = pg;
    for (int t = 0; t < 4; ++t) tabs[t].setToggleState (t == pg, juce::dontSendNotification);
    for (auto& pc : pageComps) pc.second->setVisible (pc.first == -1 || pc.first == page);
    if (page == 0) for (auto& c : oscCards) c->resized();
    if (page == 0) lfoCard.refresh();
    repaint();
}

void PsyMiniEditor::refreshPresetBox()
{
    proc.refreshUserPresets();
    presetBox.clear (juce::dontSendNotification);
    const auto names = proc.getPresetNames();
    for (int i = 0; i < names.size(); ++i) presetBox.addItem (names[i], i + 1);
    presetBox.setSelectedId (proc.currentPreset + 1, juce::dontSendNotification);
    lastPresetCounter = proc.presetChanged.load();
}

void PsyMiniEditor::repaintKnobs()
{
    std::function<void (juce::Component&)> rec = [&] (juce::Component& c)
    {
        for (auto* ch : c.getChildren())
        {
            if (auto* mk = dynamic_cast<ModKnob*> (ch)) mk->repaint();
            else rec (*ch);
        }
    };
    rec (*this);
}

void PsyMiniEditor::updateModCache (bool force)
{
    juce::int64 h = 1469598103934665603LL;
    for (int s = 1; s <= Mod::numSlots; ++s)
        for (auto suf : { "_src", "_dst", "_amt" })
        {
            const float v = proc.apvts.getRawParameterValue ("mm" + juce::String (s) + suf)->load();
            h = (h ^ (juce::int64) juce::roundToInt (v * 1000.0f)) * 1099511628211LL;
        }
    if (! force && h == lastModHash) return;
    lastModHash = h;
    ModKnob::modCache = proc.getModulations();
    for (int s = 0; s < Mod::numSlots; ++s)
    {
        const int src = (int) proc.apvts.getRawParameterValue ("mm" + juce::String (s + 1) + "_src")->load();
        mmAmt[(size_t) s]->getProperties().set ("colour", (juce::int64) Ui::sourceColour (src).getARGB());
        mmAmt[(size_t) s]->repaint();
    }
    repaintKnobs();
}

void PsyMiniEditor::dragOperationStarted (const juce::DragAndDropTarget::SourceDetails&)
{
    ModKnob::dragActive = true;
    repaintKnobs();
}

void PsyMiniEditor::dragOperationEnded (const juce::DragAndDropTarget::SourceDetails&)
{
    ModKnob::dragActive = false;
    repaintKnobs();
}

//==============================================================================
void PsyMiniEditor::resized()
{
    cards.clear();
    captions.clear();
    auto card = [&] (int pg, const juce::String& t, juce::Rectangle<int> r) { cards.push_back ({ pg, t, r }); return r.reduced (10, 6).withTrimmedTop (22); };
    auto place = [&] (const juce::String& id, juce::Rectangle<int> r) { knobs.at (id)->setBounds (r.reduced (2, 0)); };

    // header
    {
        int x = 250;
        prevPreset.setBounds (x, 12, 28, 28); x += 32;
        presetBox.setBounds (x, 12, 340, 28); x += 344;
        nextPreset.setBounds (x, 12, 28, 28); x += 34;
        savePreset.setBounds (x, 12, 64, 28);
        for (int t = 0; t < 4; ++t) tabs[t].setBounds (W - 12 - (4 - t) * 90, 12, 84, 28);
    }
    // colonna sorgenti
    {
        auto a = card (-1, "MODULATORS", { 12, 60, 124, H - 72 });
        captions.push_back ({ -1, "trascina sui knob", a.removeFromTop (14) });
        a.removeFromTop (4);
        for (auto& c : chips) { c->setBounds (a.removeFromTop (30).withTrimmedBottom (2)); a.removeFromTop (8); }
    }

    // ===== VOICE
    {
        const int cw = (mainW - 16) / 3;
        for (int k = 0; k < 3; ++k) oscCards[k]->setBounds (mainX + k * (cw + 8), 60, cw, 344);
        auto f = card (0, "FILTER", { mainX, 412, 300, 252 });
        place ("flt_type", cellOf (f, 3, 2, 0, 0)); place ("cutoff", cellOf (f, 3, 2, 1, 0)); place ("reso", cellOf (f, 3, 2, 2, 0));
        place ("contour", cellOf (f, 3, 2, 0, 1)); place ("kbd", cellOf (f, 3, 2, 1, 1));    place ("drive", cellOf (f, 3, 2, 2, 1));
        envCard.setBounds (mainX + 308, 412, 340, 252);
        lfoCard.setBounds (mainX + 656, 412, mainW - 656, 252);
    }

    // ===== MATRIX
    {
        auto a = card (1, "MODULATION MATRIX   (anche via drag & drop dalle sorgenti a sinistra)", { mainX, 60, mainW, 604 });
        a.removeFromTop (6);
        for (int s = 0; s < Mod::numSlots; ++s)
        {
            auto r = cellOf (a, 2, 8, s / 8, s % 8).reduced (8, 10);
            captions.push_back ({ 1, juce::String (s + 1), r.removeFromLeft (24) });
            mmSrc[(size_t) s]->setBounds (r.removeFromLeft (130).withSizeKeepingCentre (130, 28));
            captions.push_back ({ 1, ">", r.removeFromLeft (18).withTrimmedLeft (5) });
            mmDst[(size_t) s]->setBounds (r.removeFromLeft (160).withSizeKeepingCentre (160, 28));
            mmDel[(size_t) s]->setBounds (r.removeFromRight (28).withSizeKeepingCentre (26, 26));
            r.removeFromLeft (8); r.removeFromRight (6);
            mmAmt[(size_t) s]->setBounds (r.withSizeKeepingCentre (r.getWidth(), 34));
        }
    }

    // ===== SEQ
    {
        auto a = card (2, "SEQUENCER", { mainX, 60, 420, 140 });
        int i = 0;
        for (auto id : { "seq_mode", "seq_rate", "seq_len", "seq_gate", "seq_swing" }) place (id, cellOf (a, 5, 1, i++, 0));
        auto b = card (2, "ARPEGGIATOR", { mainX + 428, 60, 230, 140 });
        toggles.at ("seq_latch")->setBounds (b.removeFromRight (76).withSizeKeepingCentre (76, 24));
        place ("arp_dir", cellOf (b, 2, 1, 0, 0)); place ("arp_oct", cellOf (b, 2, 1, 1, 0));
        auto c = card (2, "SCALE", { mainX + 666, 60, 200, 140 });
        place ("scale_root", c.removeFromLeft (64));
        auto rr = c.reduced (4, 0);
        if (auto* sc = findChildWithID ("scale_type")) sc->setBounds (rr.removeFromTop (rr.getHeight() / 2).withSizeKeepingCentre (rr.getWidth(), 26));
        toggles.at ("scale_lock")->setBounds (rr.withSizeKeepingCentre (rr.getWidth(), 24));
        auto d = card (2, "GENERATIVE", { mainX + 874, 60, mainW - 874, 140 });
        i = 0;
        for (auto id : { "gen_density", "gen_range", "gen_mutate" }) place (id, cellOf (d, 3, 1, i++, 0));
        auto e = card (2, "STEP EDITOR", { mainX, 208, mainW, 456 });
        auto bar = e.removeFromTop (30);
        captions.push_back ({ 2, "click/trascina per editare  -  tasto destro su NOTE = 0  -  le note seguono la scala", bar.removeFromLeft (bar.getWidth() - 6 * 92) });
        for (auto* bt : { &rndAll, &rndNotes, &mutateBtn, &shiftL, &shiftR, &clearBtn }) bt->setBounds (bar.removeFromLeft (92).reduced (3, 2));
        e.removeFromTop (4);
        stepEditor.setBounds (e);
    }

    // ===== FX
    {
        const int w3 = (mainW - 16) / 3;
        auto fxCard = [&] (const juce::String& t, juce::Rectangle<int> r, const char* onId, std::initializer_list<const char*> ids, const char* extra = nullptr)
        {
            auto a = card (3, t, r);
            auto top = a.removeFromTop (26);
            toggles.at (onId)->setBounds (top.removeFromLeft (80));
            if (extra != nullptr) toggles.at (extra)->setBounds (top.removeFromLeft (130));
            a = a.withSizeKeepingCentre (a.getWidth(), juce::jmin (a.getHeight(), 110));
            int i = 0;
            const int n = (int) ids.size();
            for (auto id : ids) place (id, cellOf (a, n, 1, i++, 0));
        };
        fxCard ("DISTORTION", { mainX, 60, w3, 296 }, "fx_dist_on", { "fx_dist_type", "fx_dist_drive", "fx_dist_mix" });
        fxCard ("CHORUS", { mainX + w3 + 8, 60, w3, 296 }, "fx_cho_on", { "fx_cho_rate", "fx_cho_depth", "fx_cho_mix" });
        fxCard ("PHASER", { mainX + 2 * (w3 + 8), 60, w3, 296 }, "fx_pha_on", { "fx_pha_rate", "fx_pha_depth", "fx_pha_fb", "fx_pha_mix" });
        const int w2 = (mainW - 8) / 2;
        fxCard ("DELAY (TEMPO SYNC)", { mainX, 364, w2, 300 }, "fx_dly_on", { "fx_dly_div", "fx_dly_fb", "fx_dly_tone", "fx_dly_mix" }, "fx_dly_ping");
        fxCard ("REVERB", { mainX + w2 + 8, 364, w2, 300 }, "fx_rev_on", { "fx_rev_size", "fx_rev_damp", "fx_rev_width", "fx_rev_mix" });
    }

    // ===== striscia inferiore
    {
        const int y = 672, h = H - y - 12;
        auto m = card (-1, "", { mainX, y, 300, h });
        m = juce::Rectangle<int> (mainX + 6, y + 6, 288, h - 12);
        for (int i = 0; i < 4; ++i) place ("macro" + juce::String (i + 1), cellOf (m, 4, 1, i, 0));
        auto v = juce::Rectangle<int> (mainX + 308, y, 380, h);
        cards.push_back ({ -1, "", v });
        v = v.reduced (6);
        int i = 0;
        for (auto id : { "mode", "glide", "bend", "vel", "noise" }) place (id, cellOf (v, 5, 1, i++, 0));
        scope.setBounds (mainX + 696, y, mainW - 696 - 96, h);
        auto o = juce::Rectangle<int> (W - 12 - 88, y, 88, h);
        cards.push_back ({ -1, "", o });
        place ("master", o.reduced (6));
    }
}

void PsyMiniEditor::paint (juce::Graphics& g)
{
    g.fillAll (Ui::bg);
    g.setColour (Ui::text);
    g.setFont (Ui::font (28.0f));
    g.drawText ("PsyMini", 16, 8, 140, 36, juce::Justification::centredLeft);
    g.setColour (Ui::accent);
    g.setFont (Ui::font (11.0f));
    g.drawText ("v3", 138, 22, 40, 14, juce::Justification::centredLeft);
    g.setColour (Ui::dim);
    g.setFont (Ui::font (10.0f, false));
    g.drawText ("HITECH", 160, 22, 80, 14, juce::Justification::centredLeft, true);

    for (auto& c : cards)
        if (c.page == -1 || c.page == page) Ui::drawCard (g, c.r, c.title);
    g.setFont (Ui::font (11.0f));
    for (auto& [pg, txt, r] : captions)
    {
        if (pg != -1 && pg != page) continue;
        g.setColour (txt.length() <= 2 ? Ui::accent : Ui::dim);
        g.drawText (txt, r, juce::Justification::centredLeft, true);
    }
}

void PsyMiniEditor::timerCallback()
{
    updateModCache (false);
    if (proc.presetChanged.load() != lastPresetCounter) { refreshPresetBox(); for (auto& c : oscCards) c->resized(); lfoCard.refresh(); }

    for (auto& c : chips) c->repaint();
    scope.repaint();
    if (page == 0)
    {
        for (auto& c : oscCards) { c->refresh(); c->display.repaint(); }
        envCard.view.repaint();
        lfoCard.refresh();
        lfoCard.editor.repaint();
    }
    if (page == 2)
    {
        stepEditor.repaint();
        const int sm = (int) proc.apvts.getRawParameterValue ("seq_mode")->load();
        knobs.at ("arp_dir")->setEnabled (sm == 1);
        knobs.at ("arp_oct")->setEnabled (sm == 1);
        for (auto id : { "gen_density", "gen_range", "gen_mutate" }) knobs.at (id)->setEnabled (sm == 3);
    }
}
