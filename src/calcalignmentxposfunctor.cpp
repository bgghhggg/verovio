/////////////////////////////////////////////////////////////////////////////
// Name:        calcalignmentxposfunctor.cpp
// Author:      David Bauer
// Created:     2023
// Copyright (c) Authors and others. All rights reserved.
/////////////////////////////////////////////////////////////////////////////

#include "calcalignmentxposfunctor.h"

//----------------------------------------------------------------------------

#include "chord.h"
#include "comparison.h"
#include "doc.h"
#include "measure.h"
#include "note.h"
#include "system.h"

//----------------------------------------------------------------------------

namespace vrv {

//----------------------------------------------------------------------------
// CalcAlignmentXPosFunctor
//----------------------------------------------------------------------------

CalcAlignmentXPosFunctor::CalcAlignmentXPosFunctor(Doc *doc) : DocFunctor(doc)
{
    m_previousTime = 0;
    m_previousXRel = 0;
    m_longestActualDur = DURATION_NONE;
    m_estimatedJustificationRatio = 1.0;
    m_lastNonTimestamp = NULL;
    m_measureAligner = NULL;
    m_baseDuration = 0.0;
    if (doc->GetOptions()->m_spacingByShortest.GetValue() > 0.0) {
        // The commonest short note, and no longer than the option allows
        m_baseDuration
            = std::min(CommonShortestDuration(doc).ToDouble(), doc->GetOptions()->m_spacingBaseLongest.GetValue());
    }
}

Fraction CalcAlignmentXPosFunctor::CommonShortestDuration(const Doc *doc)
{
    // How many measures have each length as their shortest
    std::map<Fraction, int> counts;
    ListOfConstObjects measures = doc->FindAllDescendantsByType(MEASURE, false);
    for (const Object *measure : measures) {
        ListOfConstObjects elements;
        ClassIdsComparison ids({ CHORD, NOTE, REST });
        measure->FindAllDescendantsByComparison(&elements, &ids);
        Fraction shortest(0);
        for (const Object *object : elements) {
            const LayerElement *element = vrv_cast<const LayerElement *>(object);
            assert(element);
            if (element->IsGraceNote()) continue;
            // A chord counts once, by its own length
            if (element->Is(NOTE) && vrv_cast<const Note *>(element)->IsChordTone()) continue;
            const Fraction duration = element->GetAlignmentDuration(true);
            if ((duration > Fraction(0)) && ((shortest == Fraction(0)) || (duration < shortest))) shortest = duration;
        }
        if (shortest > Fraction(0)) ++counts[shortest];
    }
    if (counts.empty()) return Fraction(0);

    // The map runs from the shortest length up, so of two found equally often the shorter is kept
    Fraction common(0);
    int most = 0;
    for (const auto &[duration, count] : counts) {
        if (count > most) {
            most = count;
            common = duration;
        }
    }
    return common;
}

FunctorCode CalcAlignmentXPosFunctor::VisitAlignment(Alignment *alignment)
{
    // Do not set an x pos for anything before the barline (including it)
    if (alignment->GetType() <= ALIGNMENT_MEASURE_LEFT_BARLINE) return FUNCTOR_CONTINUE;

    int intervalXRel = 0;
    Fraction intervalTime = alignment->GetTime() - m_previousTime;

    if (alignment->GetType() > ALIGNMENT_MEASURE_RIGHT_BARLINE) {
        intervalTime = 0;
    }

    // Do not move aligners that are only time-stamps at this stage but add it to the pending list
    if (alignment->HasTimestampOnly()) {
        m_timestamps.push_back(alignment);
        return FUNCTOR_CONTINUE;
    }

    if ((intervalTime > 0) && (m_baseDuration > 0.0)) {
        // From the commonest short note: that note takes a fixed room, each doubling of a length adds one step more,
        // and a shorter note gives up room in proportion to its length (the minimal distances keep heads apart)
        const double step = m_doc->GetOptions()->m_spacingByShortest.GetValue();
        const double shortestSteps = m_doc->GetOptions()->m_spacingShortestSpace.GetValue();
        const double ratio = intervalTime.ToDouble() / m_baseDuration;
        const double steps = (ratio >= 1.0) ? (shortestSteps + log2(ratio)) : (shortestSteps - 1.0 + ratio);
        // Staff spaces to the units the position is counted in
        intervalXRel = int(std::max(0.0, steps) * step * 2.0 * m_doc->GetDrawingUnit(100) / DEFINITION_FACTOR);
    }
    else if (intervalTime > 0) {
        intervalXRel = Alignment::HorizontalSpaceForDuration(intervalTime, m_longestActualDur,
            m_doc->GetOptions()->m_spacingLinear.GetValue(), m_doc->GetOptions()->m_spacingNonLinear.GetValue());
        // LogDebug("CalcAlignmentXPos: intervalTime=%.2f intervalXRel=%d", intervalTime, intervalXRel);
    }

    const MapOfIntGraceAligners &graceAligners = alignment->GetGraceAligners();
    for (const auto &[key, value] : graceAligners) {
        value->SetGraceAlignmentXPos(m_doc);
    }

    alignment->SetXRel(m_previousXRel + intervalXRel * DEFINITION_FACTOR * m_estimatedJustificationRatio);
    m_previousTime = alignment->GetTime();
    m_previousXRel = alignment->GetXRel();

    // This is an alignment which is not timestamp only. If we have a list of pending timestamp
    // alignments, then we now need to move them appropriately
    if (!m_timestamps.empty() && m_lastNonTimestamp) {
        int startXRel = m_lastNonTimestamp->GetXRel();
        Fraction startTime = m_lastNonTimestamp->GetTime();
        Fraction endTime = alignment->GetTime();
        // We have timestamp alignments between the left barline and the first beat. We need
        // to use the MeasureAligner::m_initialTstampDur to calculate the time (percentage) position
        if (m_lastNonTimestamp->GetType() == ALIGNMENT_MEASURE_LEFT_BARLINE) {
            startTime = m_measureAligner->GetInitialTstampDur();
        }
        // The duration since the last alignment and the current one
        Fraction duration = endTime - startTime;
        int space = alignment->GetXRel() - m_lastNonTimestamp->GetXRel();
        // For each timestamp alignment, move them proportionally to the space we currently have
        for (auto &tsAlignment : m_timestamps) {
            // Avoid division by zero (nothing to move with the alignment anyway
            if (duration == 0) break;
            double percent = ((tsAlignment->GetTime() - startTime) / duration).ToDouble();
            tsAlignment->SetXRel(startXRel + space * percent);
        }
        m_timestamps.clear();
    }

    // Do not use clef change and gracenote alignment as reference since these are not aligned at this stage
    if (!alignment->IsOfType({ ALIGNMENT_CLEF, ALIGNMENT_GRACENOTE, ALIGNMENT_CLEF_AFTER_GRACE }))
        m_lastNonTimestamp = alignment;

    return FUNCTOR_CONTINUE;
}

FunctorCode CalcAlignmentXPosFunctor::VisitMeasure(Measure *measure)
{
    // We start a new Measure
    // Reset the previous time position and x_rel to 0;
    m_previousTime = 0;
    // We un-measured music we never have a left barline, so do not add a default space
    m_previousXRel = (measure->IsMeasuredMusic()) ? m_doc->GetDrawingUnit(100) : 0;

    measure->m_measureAligner.Process(*this);

    return FUNCTOR_SIBLINGS;
}

FunctorCode CalcAlignmentXPosFunctor::VisitMeasureAligner(MeasureAligner *measureAligner)
{

    m_lastNonTimestamp = measureAligner->GetLeftBarLineAlignment();
    m_measureAligner = measureAligner;

    return FUNCTOR_CONTINUE;
}

FunctorCode CalcAlignmentXPosFunctor::VisitSystem(System *system)
{
    const double ratio = system->EstimateJustificationRatio(m_doc);
    if ((!system->IsLastOfMdiv() && !system->IsLastOfSelection()) || (ratio < m_estimatedJustificationRatio)) {
        m_estimatedJustificationRatio = ratio;
    }

    return FUNCTOR_CONTINUE;
}

} // namespace vrv
