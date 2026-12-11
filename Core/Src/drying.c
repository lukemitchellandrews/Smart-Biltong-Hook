#include "drying.h"
#include <stdint.h>
#include <math.h>

/*
	Drying is modelled using exponential decay:
	W(t) = W_inf + (W_0 - W_inf) * exp(-k*t)
	W_inf is the assumed equilibrium weight (30% of original weight)
	Aka the point at which the meat cant dry more
	W_0 is start weight.

	We use the natural log to make it easier to have running totals.
	This also prevents needing to stroe the data
	So taking the natural log linearises the equation:
	y = ln((W - W_inf) / (W_0 - W_inf)) = -k*t

	Using least squares regression gives k = -sum(t*y) / sum(t*t).

	Remaining drying time is calculated by rearranging the model:
	ETA = ln((W_current - W_inf) / (W_target - W_inf)) / k
	All time values are in hours and weights are in grams.
*/

// External user inputs pulled in from main
extern float original_weight;
extern float target_percent;

// Initial drying model (from online data, 30% esitmated based on Luke experience)
#define INITIAL_K 0.012f
#define EQUILIBRIUM_PERCENT 0.30f

// Running regression totals used for eta
static float sum_ty = 0.0f;
static float sum_tt = 0.0f;

static uint32_t sample_count = 0;

static float drying_k = INITIAL_K;


// Starts a new drying session
void dryingInit(void) {
    sum_ty = 0.0f;
    sum_tt = 0.0f;
    sample_count = 0;
    drying_k = INITIAL_K;
}


// Add new weight measurmenet to the running totals
void dryingStoreSample(float time_hours, float weight) {
    float equilibrium_weight = original_weight * EQUILIBRIUM_PERCENT;

    // ignore invalid measurements
    if (!isfinite(weight) || !isfinite(time_hours)
            || !isfinite(original_weight)
            || original_weight <= 0.0f
            || weight <= equilibrium_weight
            || time_hours <= 0.0f) {
        return;
    }

    // Transform exponential data into linear data
    float y = logf((weight - equilibrium_weight) / (original_weight - equilibrium_weight));

    // Update running regression totals
    sum_ty += time_hours * y;

    sum_tt += time_hours * time_hours;

    sample_count++;
}


// Recalculates the drying rate
void dryingUpdatePrediction(void) {
    // Hold until enough data has been collected
    if (sample_count < 3 || sum_tt <= 0.0f) {
        return;
    }

    // Find gradient of the line of best fit
    float fitted_k = -sum_ty / sum_tt;

    if (isfinite(fitted_k) && fitted_k > 0.0f) {
        drying_k = fitted_k;
    }
}


// Returns estimated remaining drying time in hours
float dryingGetETA(float weight) {
    float target_weight = original_weight * target_percent / 100.0f;
    float equilibrium_weight = original_weight * EQUILIBRIUM_PERCENT;

    // Check for invalid inputs
    if (!isfinite(weight) || !isfinite(original_weight) || !isfinite(target_percent)
            || original_weight <= 0.0f || target_percent <= 0.0f || target_percent >= 100.0f
            || weight <= 0.0f) {
        return NAN;
    }

    // Target weight has been reached
    if (weight <= target_weight) {
        return 0.0f;
    }

    // Target cannot be reached under current model
    if (target_weight <= equilibrium_weight
            || drying_k <= 0.0f) {
        return NAN;
    }

    // Calculate remaining drying time
    float remaining_time = logf(
            (weight - equilibrium_weight)
            / (target_weight - equilibrium_weight)
            ) / drying_k;

    return remaining_time;
}


// Returns drying progress from 0-100 percent
float dryingGetProgress(float weight) {
    float target_weight = original_weight * target_percent / 100.0f;

    if (!isfinite(weight) || !isfinite(original_weight) || !isfinite(target_percent)
            || original_weight <= 0.0f || target_percent <= 0.0f || target_percent >= 100.0f || weight <= 0.0f) {
        return NAN;
    }

    float progress = (100.0f * (original_weight - weight) / (original_weight - target_weight));

    // checks within range of 0-100
    if (progress > 100.0f) {
        return 100.0f;
    }

    if (progress < 0.0f) {
        return 0.0f;
    }

    return progress;
}


// Returns the current estimated drying rate
// Used for testing
float dryingGetK(void) {
    return drying_k;
}
