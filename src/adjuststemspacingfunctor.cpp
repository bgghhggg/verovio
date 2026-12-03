/////////////////////////////////////////////////////////////////////////////
// Name:        adjuststemspacingfunctor.cpp
// Author:      Practice Farm
// Created:     2026
// Copyright (c) Authors and others. All rights reserved.
/////////////////////////////////////////////////////////////////////////////

#include "adjuststemspacingfunctor.h"

//----------------------------------------------------------------------------

#include <numeric>

//----------------------------------------------------------------------------

#include "beam.h"
#include "chord.h"
#include "comparison.h"
#include "doc.h"
#include "horizontalaligner.h"
#include "layer.h"
#include "measure.h"
#include "note.h"
#include "staff.h"
#include "stem.h"
#include "vrv.h"

//----------------------------------------------------------------------------

namespace vrv {

//----------------------------------------------------------------------------
// AdjustStemSpacingFunctor
//----------------------------------------------------------------------------

AdjustStemSpacingFunctor::AdjustStemSpacingFunctor(Doc *doc, bool widen) : DocFunctor(doc)
{
    m_amount = m_doc->GetOptions()->m_stemSpacingCorrection.GetValue();
    m_widen = widen;
}

FunctorCode AdjustStemSpacingFunctor::VisitLayer(Layer *layer)
{
    if (m_amount <= 0.0) return FUNCTOR_SIBLINGS;

    Staff *staff = vrv_cast<Staff *>(layer->GetFirstAncestor(STAFF));
    if (!staff || staff->IsTablature()) return FUNCTOR_SIBLINGS;
    const int unit = m_doc->GetDrawingUnit(staff->m_drawingStaffSize);
    // A normal stem: three and a half spaces
    const int normalStem = 7 * unit;

    ListOfObjects objects;
    ClassIdsComparison comparison({ CHORD, NOTE, REST, SPACE, MREST, MULTIREST, MSPACE });
    layer->FindAllDescendantsByComparison(&objects, &comparison);

    LayerElement *previous = NULL;
    Stem *previousStem = NULL;
    for (Object *object : objects) {
        LayerElement *element = vrv_cast<LayerElement *>(object);
        assert(element);
        if (element->Is(NOTE) && vrv_cast<Note *>(element)->IsChordTone()) continue;
        // A grace note stands in front of its note and is no neighbour of either side
        if (element->IsGraceNote()) continue;

        Stem *stem = NULL;
        if (element->Is(CHORD) || element->Is(NOTE)) {
            Layer *crossLayer = NULL;
            StemmedDrawingInterface *interface = element->GetStemmedDrawingInterface();
            if (interface && !element->GetCrossStaff(crossLayer)) stem = interface->GetDrawingStem();
            if (stem && (stem->IsVirtual() || (stem->GetDrawingStemLen() == 0))) stem = NULL;
        }
        if (!stem) {
            // A rest, a whole note: the notes on either side of it are not neighbours
            previous = NULL;
            previousStem = NULL;
            continue;
        }

        if (previous && previous->GetAlignment() && element->GetAlignment()
            && (element->GetAlignment()->GetXRel() > previous->GetAlignment()->GetXRel())) {
            int wanted = 0;
            const data_STEMDIRECTION first = previousStem->GetDrawingStemDir();
            const data_STEMDIRECTION second = stem->GetDrawingStemDir();
            const bool opposite = ((first == STEMDIRECTION_up) && (second == STEMDIRECTION_down))
                || ((first == STEMDIRECTION_down) && (second == STEMDIRECTION_up));
            const Beam *beam = element->GetAncestorBeam();
            if (opposite && !(beam && (beam == previous->GetAncestorBeam()))) {
                // How much of the two stems stands side by side
                const int firstNear = previousStem->GetDrawingY();
                const int firstFar
                    = firstNear - (previousStem->GetDrawingStemLen() + previousStem->GetDrawingStemAdjust());
                const int secondNear = stem->GetDrawingY();
                const int secondFar = secondNear - (stem->GetDrawingStemLen() + stem->GetDrawingStemAdjust());
                const int overlap = std::min(std::max(firstNear, firstFar), std::max(secondNear, secondFar))
                    - std::max(std::min(firstNear, firstFar), std::min(secondNear, secondFar));
                if (overlap > 0) {
                    const double share = std::min(1.0, static_cast<double>(overlap) / normalStem);
                    wanted = static_cast<int>(std::lround(share * m_amount * unit));
                    // Stem down then stem up: the stems stand apart, and the notes come nearer
                    if (first == STEMDIRECTION_down) wanted = -wanted;
                }
            }
            m_wanted[{ previous->GetAlignment(), element->GetAlignment() }].push_back(wanted);
        }

        previous = element;
        previousStem = stem;
    }

    return FUNCTOR_SIBLINGS;
}

FunctorCode AdjustStemSpacingFunctor::VisitMeasure(Measure *measure)
{
    m_wanted.clear();
    return FUNCTOR_CONTINUE;
}

FunctorCode AdjustStemSpacingFunctor::VisitMeasureEnd(Measure *measure)
{
    ArrayOfAdjustmentTuples adjustments;
    for (const auto &[pair, values] : m_wanted) {
        // Staves and voices that share the two places share the move: the mean of what each asks, none included
        const int mean = std::accumulate(values.begin(), values.end(), 0) / static_cast<int>(values.size());
        if (m_widen ? (mean > 0) : (mean < 0)) adjustments.push_back(std::make_tuple(pair.first, pair.second, mean));
    }
    // Left to right, since each one moves everything after it
    std::sort(adjustments.begin(), adjustments.end(),
        [](const auto &a, const auto &b) { return std::get<0>(a)->GetXRel() < std::get<0>(b)->GetXRel(); });
    if (!adjustments.empty()) measure->m_measureAligner.AdjustProportionally(adjustments);
    m_wanted.clear();
    return FUNCTOR_CONTINUE;
}

} // namespace vrv
