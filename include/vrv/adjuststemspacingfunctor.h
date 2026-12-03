/////////////////////////////////////////////////////////////////////////////
// Name:        adjuststemspacingfunctor.h
// Author:      Practice Farm
// Created:     2026
// Copyright (c) Authors and others. All rights reserved.
/////////////////////////////////////////////////////////////////////////////

#ifndef __VRV_ADJUSTSTEMSPACINGFUNCTOR_H__
#define __VRV_ADJUSTSTEMSPACINGFUNCTOR_H__

#include "functor.h"

namespace vrv {

class Alignment;

//----------------------------------------------------------------------------
// AdjustStemSpacingFunctor
//----------------------------------------------------------------------------

/**
 * This class spaces two neighbouring notes whose stems go opposite ways by what the eye reads, the stems, and not
 * only by the noteheads. A stem-up note followed by a stem-down one has its stems a notehead nearer than the heads
 * are, and is set a little farther apart; a stem-down note followed by a stem-up one has them a notehead farther,
 * and is set a little nearer. The amount is the stemSpacingCorrection option for two stems that stand side by side
 * for a whole normal stem length, and less in proportion as they overlap less. Notes of one beam are left alone,
 * and staves or voices that share the two places share the move: each asks, and the mean is taken.
 * The pass runs twice: bringing notes nearer before the collision pass, which keeps what room they must have, and
 * setting them farther apart after it. Nothing happens when the option is 0.
 */
class AdjustStemSpacingFunctor : public DocFunctor {
public:
    /**
     * @name Constructors, destructors
     */
    ///@{
    AdjustStemSpacingFunctor(Doc *doc, bool widen);
    virtual ~AdjustStemSpacingFunctor() = default;
    ///@}

    /*
     * Abstract base implementation
     */
    bool ImplementsEndInterface() const override { return true; }

    /*
     * Functor interface
     */
    ///@{
    FunctorCode VisitLayer(Layer *layer) override;
    FunctorCode VisitMeasure(Measure *measure) override;
    FunctorCode VisitMeasureEnd(Measure *measure) override;
    ///@}

protected:
    //
private:
    //
public:
    //
private:
    // The correction for two fully overlapping stems, in MEI units; 0 if off
    double m_amount;
    // Whether this run sets notes farther apart (true) or brings them nearer (false)
    bool m_widen;
    // What each pair of neighbouring alignments is asked for in the current measure, by every layer that has
    // stemmed notes on both (0 for stems that go the same way)
    std::map<std::pair<Alignment *, Alignment *>, std::vector<int>> m_wanted;
};

} // namespace vrv

#endif // __VRV_ADJUSTSTEMSPACINGFUNCTOR_H__
