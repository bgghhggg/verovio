/////////////////////////////////////////////////////////////////////////////
// Name:        adjustslursfunctor.h
// Author:      David Bauer
// Created:     2023
// Copyright (c) Authors and others. All rights reserved.
/////////////////////////////////////////////////////////////////////////////

#ifndef __VRV_ADJUSTSLURSFUNCTOR_H__
#define __VRV_ADJUSTSLURSFUNCTOR_H__

#include "functor.h"
#include "slur.h"

namespace vrv {

//----------------------------------------------------------------------------
// ControlPointConstraint
//----------------------------------------------------------------------------
/**
 * This represents a constraint ax + by >= c where x and y are
 * vertical control point adjustments
 */
struct ControlPointConstraint {
    double a;
    double b;
    double c;
};

//----------------------------------------------------------------------------
// SlurShapeTrial
//----------------------------------------------------------------------------
/**
 * One shape tried for a slur (slurShapeByScore): each end lifted away from its note, and each control point stood
 * in from its end by a part of the slur's width (zero leaves the control point where the usual rule puts it)
 */
struct SlurShapeTrial {
    int liftLeft;
    int liftRight;
    double indentLeft;
    double indentRight;
    // The tuplet numbers under the slur are left out of its collisions, and moved out of the finished slur
    bool numbersOut;
};

//----------------------------------------------------------------------------
// ControlPointAdjustment
//----------------------------------------------------------------------------
/**
 * A vertical adjustment of bezier control points
 */
struct ControlPointAdjustment {
    int leftShift;
    int rightShift;
    bool moveUpwards;
    int requestedStaffSpace;
};

//----------------------------------------------------------------------------
// AdjustSlursFunctor
//----------------------------------------------------------------------------

/**
 * This class adjusts the position of slurs.
 */
class AdjustSlursFunctor : public DocFunctor {
public:
    /**
     * @name Constructors, destructors
     */
    ///@{
    AdjustSlursFunctor(Doc *doc);
    virtual ~AdjustSlursFunctor() = default;
    ///@}

    /*
     * Abstract base implementation
     */
    bool ImplementsEndInterface() const override { return false; }

    /*
     * Check existence of cross-staff slurs
     */
    bool HasCrossStaffSlurs() const { return m_crossStaffSlurs; }

    /*
     * Reset the current slur and curve
     */
    void ResetCurrent();

    /*
     * Functor interface
     */
    ///@{
    FunctorCode VisitStaffAlignment(StaffAlignment *staffAlignment) override;
    FunctorCode VisitSystem(System *system) override;
    ///@}

protected:
    //
private:
    /**
     * High level helper functions
     */
    ///@{
    void AdjustSlur(int unit) const;

    void AdjustOuterSlur(const ArrayOfFloatingCurvePositioners &innerCurves, int unit) const;
    ///@}

    /**
     * Intermediate level helper functions
     */
    ///@{
    // Discard certain spanned elements
    void FilterSpannedElements(const BezierCurve &bezierCurve, int margin) const;

    // Take back the tuplet numbers left out as beyond the curve that the curve now reaches; true if any
    bool RestoreTupletNums(const BezierCurve &bezierCurve, int margin) const;

    // Detect collisions near the endpoints
    NearEndCollision DetectCollisionsNearEnd(const BezierCurve &bezierCurve, int margin) const;

    // Calculate the vertical shift of the slur end points
    std::pair<int, int> CalcEndPointShift(const BezierCurve &bezierCurve, double flexibility, int margin) const;

    // Apply the vertical shift of the slur end points
    void ApplyEndPointShift(BezierCurve &bezierCurve, int endPointShiftLeft, int endPointShiftRight) const;

    // Calculate slur from bulge values
    void AdjustSlurFromBulge(BezierCurve &bezierCurve, int unit) const;

    // Check whether control points should be adjusted horizontally
    bool AllowControlOffsetAdjustment(const BezierCurve &bezierCurve, double symmetry, int unit) const;

    // Calculate the horizontal control point offset
    std::tuple<bool, int, int> CalcControlPointOffset(const BezierCurve &bezierCurve, int margin) const;

    // Calculate the vertical control point shift
    ControlPointAdjustment CalcControlPointVerticalShift(
        const BezierCurve &bezierCurve, double symmetry, int margin) const;

    // Solve the constraints for vertical control point adjustment
    std::pair<int, int> SolveControlPointConstraints(
        const std::list<ControlPointConstraint> &constraints, double symmetry = 0.0) const;

    // Improve the slur shape by adjusting the control point heights
    void AdjustSlurShape(BezierCurve &bezierCurve, curvature_CURVEDIR dir, int unit) const;

    /**
     * Limit the height of a slur against its length: a slur that had to arch over something in its middle lifts
     * both ends by the excess and flattens, its highest point staying where the obstacles put it.
     */
    void LimitSlurHeight(BezierCurve &bezierCurve, curvature_CURVEDIR dir, int unit) const;
    ///@}

    /**
     * @name With slurShapeByScore, a slur whose end was stood on end by what it had to clear is shaped again. Other
     * places for the control points and small lifts of the ends are tried through the same steps, each shape is
     * scored, and the best is kept.
     */
    ///@{
    // The control points placed and lifted for a curve whose ends are set (steps 4 to 6); a trial names other indents
    void ShapeFromEndPoints(BezierCurve &bezierCurve, const SlurShapeTrial *trial, int unit, int margin,
        double flexibility, double symmetry) const;

    // The ends shifted (step 3), by a trial's lifts as well, and the curve shaped from them
    void ShapeTrial(BezierCurve &bezierCurve, const SlurShapeTrial &trial, const std::vector<char> &flags, int unit,
        int margin, double flexibility, double symmetry) const;

    // What a shape costs: the lower the better
    double ScoreShape(const BezierCurve &bezierCurve, const SlurShapeTrial &trial, double allowance, int unit,
        int margin) const;

    // Try the other shapes and keep the best; true if the tuplet numbers are to be moved out of it
    bool ChooseShapeByScore(BezierCurve &bezierCurve, const BezierCurve &start, const std::vector<char> &startFlags,
        int unit, int margin, double flexibility, double symmetry) const;

    // Which spanned elements are left out of the collisions, kept and put back between trials
    std::vector<char> SpannedFlags() const;
    void RestoreSpannedFlags(const std::vector<char> &flags) const;
    // Leave the tuplet numbers that stand without a bracket out of the collisions; how many
    int LeaveOutTupletNums() const;
    ///@}

    /**
     * With slurEndsOffStaffLines, an end of the finished slur that lies on a staff line, or nearly, is moved away
     * from its note into the space
     */
    void MoveEndsOffStaffLines(BezierCurve &bezierCurve, int unit) const;

    /**
     * Make the slur a little higher or flatter where its middle lies along a staff line (slurMiddleOffStaffLines)
     */
    void MoveMiddleOffStaffLines(BezierCurve &bezierCurve, int unit, int margin) const;

    /**
     * Intermediate level helper functions for adjustment w.r.t. inner slurs
     */
    ///@{
    // Calculate the vertical control point shift
    ControlPointAdjustment CalcControlPointShift(const BezierCurve &bezierCurve,
        const ArrayOfFloatingCurvePositioners &innerCurves, double symmetry, int margin) const;

    // Calculate the vertical shift of the slur end points
    std::pair<int, int> CalcEndPointShift(const BezierCurve &bezierCurve,
        const ArrayOfFloatingCurvePositioners &innerCurves, double flexibility, int margin) const;
    ///@}

    /**
     * Low level helper functions
     */
    ///@{
    // Shift end points for collisions nearby
    void ShiftEndPoints(int &shiftLeft, int &shiftRight, double ratio, int intersection, double flexibility,
        bool isBelow, char spanningType) const;

    // Calculate the full and partial shift radii
    std::pair<double, double> CalcShiftRadii(bool forShiftLeft, double flexibility, char spanningType) const;

    // Determine a quadratic interpolation function between zero and one and evaluate it
    double CalcQuadraticInterpolation(double zeroAt, double oneAt, double arg) const;

    // Rotate the slope by a given number of degrees, but choose smaller angles if already close to the vertical axis
    // Choose doublingBound as the positive slope value where doubling has the same effect as rotating:
    // tan(atan(doublingBound) + degrees * PI / 180.0) ≈ 2.0 * doublingBound
    double RotateSlope(double slope, double degrees, double doublingBound, bool upwards) const;

    // Calculate the minimal angle <)C1P1P2 or <)P1P2C2
    float GetMinControlPointAngle(const BezierCurve &bezierCurve, float angle, int unit) const;
    ///@}

public:
    //
private:
    // Indicates that there is at least one cross-staff slur
    bool m_crossStaffSlurs;
    // The current slur
    Slur *m_currentSlur;
    // The curve positioner
    FloatingCurvePositioner *m_currentCurve;
};

} // namespace vrv

#endif // __VRV_ADJUSTSLURSFUNCTOR_H__
