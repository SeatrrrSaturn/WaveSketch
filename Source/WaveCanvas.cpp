#include "WaveCanvas.h"
#include "SketchLookAndFeel.h"
#include "WaveShapes.h"

//==============================================================================
WaveCanvas::WaveCanvas()
{
    samples.assign ((size_t) WaveSketchProcessor::kTableSize, 0.0f);
    setMouseCursor (juce::MouseCursor::CrosshairCursor);
    setOpaque (true);
}

void WaveCanvas::setData (int slotIndex, const float* data, int size)
{
    currentSlot = slotIndex;
    samples.assign ((size_t) WaveSketchProcessor::kTableSize, 0.0f);

    const int n = juce::jmin (size, (int) samples.size());
    std::copy (data, data + n, samples.begin());
    repaint();
}

int WaveCanvas::indexForX (float x) const
{
    const float pad = 6.0f;
    const float w = juce::jmax (1.0f, (float) getWidth() - pad * 2.0f);
    const float t = juce::jlimit (0.0f, 1.0f, (x - pad) / w);
    return juce::jlimit (0, (int) samples.size() - 1,
                         (int) std::round (t * (float) (samples.size() - 1)));
}

float WaveCanvas::valueForY (float y) const
{
    const float pad = 10.0f;
    const float h = juce::jmax (1.0f, (float) getHeight() - pad * 2.0f);
    const float centre = (float) getHeight() * 0.5f;
    return juce::jlimit (-1.0f, 1.0f, (centre - y) / (h * 0.5f));
}

void WaveCanvas::paintSegment (float x0, float y0, float x1, float y1)
{
    const int i0 = indexForX (x0);
    const int i1 = indexForX (x1);
    const float v1 = erasing ? 0.0f : valueForY (y1);

    if (i0 == i1)
    {
        samples[(size_t) i0] = v1;
        return;
    }

    const float v0 = erasing ? 0.0f : valueForY (y0);
    const int step = i1 > i0 ? 1 : -1;
    const int count = std::abs (i1 - i0);

    for (int k = 0; k <= count; ++k)
    {
        const int idx = i0 + k * step;
        const float t = (float) k / (float) count;
        samples[(size_t) idx] = v0 + (v1 - v0) * t;
    }
}

void WaveCanvas::clearWave()
{
    std::fill (samples.begin(), samples.end(), 0.0f);
    repaint();
    if (onEdit) onEdit();
    if (onEditFinished) onEditFinished();
}

void WaveCanvas::smoothWave()
{
    shapes::blur (samples.data(), (int) samples.size(), 9);
    shapes::blur (samples.data(), (int) samples.size(), 5);
    shapes::normalise (samples.data(), (int) samples.size());
    repaint();
    if (onEdit) onEdit();
    if (onEditFinished) onEditFinished();
}

void WaveCanvas::normaliseWave()
{
    shapes::normalise (samples.data(), (int) samples.size());
    repaint();
    if (onEdit) onEdit();
    if (onEditFinished) onEditFinished();
}

void WaveCanvas::reverseWave()
{
    std::reverse (samples.begin() + 1, samples.end());
    repaint();
    if (onEdit) onEdit();
    if (onEditFinished) onEditFinished();
}

//==============================================================================
void WaveCanvas::mouseDown (const juce::MouseEvent& e)
{
    if (onBeginEdit) onBeginEdit();

    dragging = true;
    erasing = e.mods.isRightButtonDown();
    lastX = e.position.x;
    lastY = e.position.y;
    cursor = e.position;

    paintSegment (lastX, lastY, lastX, lastY);
    repaint();
    if (onEdit) onEdit();
}

void WaveCanvas::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragging)
        return;

    cursor = e.position;
    paintSegment (lastX, lastY, e.position.x, e.position.y);
    lastX = e.position.x;
    lastY = e.position.y;

    repaint();
    if (onEdit) onEdit();
}

void WaveCanvas::mouseUp (const juce::MouseEvent&)
{
    if (! dragging)
        return;

    dragging = false;
    erasing = false;
    shapes::seal (samples.data(), (int) samples.size(), 10);
    repaint();

    if (onEdit) onEdit();
    if (onEditFinished) onEditFinished();
}

void WaveCanvas::mouseMove (const juce::MouseEvent& e)
{
    cursor = e.position;
    repaint();
}

//==============================================================================
void WaveCanvas::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();

    // background -----------------------------------------------------------
    {
        juce::ColourGradient grad (juce::Colour (0xff0d1015), bounds.getCentreX(), bounds.getY(),
                                   juce::Colour (0xff08090c), bounds.getCentreX(), bounds.getBottom(), false);
        g.setGradientFill (grad);
        g.fillRect (bounds);
    }

    g.setColour (juce::Colour (0xff1a1e25));
    g.drawRect (bounds, 1.0f);

    const float pad = 6.0f;
    auto plot = bounds.reduced (pad, 10.0f);
    const float centreY = plot.getCentreY();

    // grid -----------------------------------------------------------------
    g.setColour (juce::Colour (0xff191d24));
    for (int i = 1; i < 8; ++i)
    {
        const float x = plot.getX() + plot.getWidth() * (float) i / 8.0f;
        g.drawLine (x, plot.getY(), x, plot.getBottom(), 1.0f);
    }
    for (int i = 1; i < 4; ++i)
    {
        const float y = plot.getY() + plot.getHeight() * (float) i / 4.0f;
        g.drawLine (plot.getX(), y, plot.getRight(), y, 1.0f);
    }

    g.setColour (juce::Colour (0xff2a3140));
    g.drawLine (plot.getX(), centreY, plot.getRight(), centreY, 1.0f);

    // wave path ------------------------------------------------------------
    const int n = (int) samples.size();
    const float halfH = plot.getHeight() * 0.5f;

    juce::Path path;
    for (int i = 0; i < n; ++i)
    {
        const float x = plot.getX() + plot.getWidth() * (float) i / (float) (n - 1);
        const float y = centreY - samples[(size_t) i] * halfH;
        if (i == 0) path.startNewSubPath (x, y);
        else        path.lineTo (x, y);
    }

    // fill under the curve -------------------------------------------------
    {
        juce::Path fill = path;
        fill.lineTo (plot.getRight(), centreY);
        fill.lineTo (plot.getX(), centreY);
        fill.closeSubPath();
        g.setColour (sk::accent.withAlpha (0.055f));
        g.fillPath (fill);
    }

    // glow + main stroke ---------------------------------------------------
    g.setColour (sk::accent.withAlpha (0.18f));
    g.strokePath (path, juce::PathStrokeType (3.6f, juce::PathStrokeType::curved,
                                             juce::PathStrokeType::rounded));
    g.setColour (sk::accent);
    g.strokePath (path, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved,
                                             juce::PathStrokeType::rounded));

    // sample ticks ---------------------------------------------------------
    g.setColour (juce::Colour (0xff3a4250));
    for (int i = 0; i < n; i += 32)
    {
        const float x = plot.getX() + plot.getWidth() * (float) i / (float) (n - 1);
        g.fillRect (x, plot.getBottom() + 2.0f, 1.0f, 3.0f);
    }

    // cursor ---------------------------------------------------------------
    if (isMouseOver() || dragging)
    {
        g.setColour (sk::second.withAlpha (dragging ? 0.55f : 0.22f));
        g.drawLine (cursor.x, plot.getY(), cursor.x, plot.getBottom(), 1.0f);
    }

    // caption --------------------------------------------------------------
    sk::drawTracked (g, "DRAW THE CYCLE  /  2048 PTS  /  RIGHT DRAG ERASES",
                     juce::Font (juce::FontOptions{}.withHeight (8.8f)),
                     juce::Colour (0xff4d5563),
                     { plot.getX() + 2.0f, plot.getBottom() - 13.0f, plot.getWidth(), 11.0f },
                     juce::Justification::centredLeft, 0.6f);
}

//==============================================================================
ScopeDisplay::ScopeDisplay (WaveSketchProcessor& p)  : proc (p)
{
    history.assign (4096, 0.0f);
    setInterceptsMouseClicks (false, false);
    proc.setScopeActive (true);
    startTimerHz (40);
}

ScopeDisplay::~ScopeDisplay()
{
    stopTimer();
    proc.setScopeActive (false);
}

void ScopeDisplay::timerCallback()
{
    proc.readScope (chunk);
    if (chunk.empty())
        return;

    const int n = (int) chunk.size();
    if ((int) history.size() + n > 4096)
        history.erase (history.begin(), history.begin() + juce::jmin (n, (int) history.size()));

    history.insert (history.end(), chunk.begin(), chunk.end());
    repaint();
}

void ScopeDisplay::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();

    g.setColour (juce::Colour (0xff090a0d));
    g.fillRect (bounds);

    g.setColour (juce::Colour (0xff1a1e25));
    g.drawRect (bounds, 1.0f);

    auto plot = bounds.reduced (8.0f, 8.0f);
    const float centreY = plot.getCentreY();

    g.setColour (juce::Colour (0xff171b22));
    for (int i = 1; i < 6; ++i)
    {
        const float x = plot.getX() + plot.getWidth() * (float) i / 6.0f;
        g.drawLine (x, plot.getY(), x, plot.getBottom(), 1.0f);
    }
    g.setColour (juce::Colour (0xff262d38));
    g.drawLine (plot.getX(), centreY, plot.getRight(), centreY, 1.0f);

    const int window = 1024;
    int len = (int) history.size();
    int start = juce::jmax (0, len - window);

    if (len > window + 2)
    {
        for (int i = start; i < juce::jmin (len - 1, start + 96); ++i)
        {
            const float a = history[(size_t) (i - 1)];
            const float b = history[(size_t) i];
            if (a < 0.0f && b >= 0.0f)
            {
                start = i;
                break;
            }
        }
    }

    juce::Path path;
    const float gain = 1.4f;

    for (int i = 0; i < window && start + i < len; ++i)
    {
        const float x = plot.getX() + plot.getWidth() * (float) i / (float) (window - 1);
        const float y = centreY - juce::jlimit (-1.0f, 1.0f, history[(size_t) (start + i)] * gain)
                                   * plot.getHeight() * 0.5f;
        if (i == 0) path.startNewSubPath (x, y);
        else        path.lineTo (x, y);
    }

    if (path.isEmpty())
        path.startNewSubPath (plot.getX(), centreY);

    g.setColour (sk::second.withAlpha (0.20f));
    g.strokePath (path, juce::PathStrokeType (3.0f));
    g.setColour (sk::second.withAlpha (0.92f));
    g.strokePath (path, juce::PathStrokeType (1.2f));
}
