// Carbs and insulin acting over time, and the BG forecast built from them. Carbs absorb along a bell
// curve; insulin acts along a fixed rapid-acting curve (5 h, peak 75 min), from boluses plus basal
// delivered above or below the scheduled rate (a scheduled basal is taken to hold BG flat).
//
// How much bolus insulin is still to act comes from Gluroo's IOB, so the insulin duration is set in one
// place (Gluroo): the logged boluses only give the curve its shape, and from now on their activity is
// scaled so what is left equals Gluroo's IOB.
//
// Forecast = latest BG + sum over 5-minute steps of (carb g/h - insulin u/h x CR) x 5/60 x CF/CR.
// No trend momentum. It is only as good as the logged carbs.
//
// No Arduino dependencies, so the host tests and previews use it as is.
#pragma once

#include <math.h>

#include <cstdint>

#include "Basal.h"
#include "Glucose.h"
#include "Treatments.h"

struct ForecastInputs {
    const TreatmentBuffer* treatments = nullptr;
    const BasalBuffer* basals = nullptr;     // delivered rates; null = basal not counted
    const uint16_t* schedCenti = nullptr;    // 48 half-hour slots of local time, u/hr x 100
    int32_t utcOffset = 0;                   // local = UTC + this (seconds)
    int carbMinutes = 300;                   // carbs are absorbed over this
    int carbPeakMin = 60;                    // fastest this long after eating
    bool haveIob = false;                    // Gluroo's IOB is known and current (else: the boluses as logged)
    int iobCenti = 0;                        // Gluroo's IOB, u x 100 (below zero when basal was held back)
    int isf = 0;                             // mg/dL per unit; 0 = no forecast
    int carbRatio = 0;                       // grams per unit; 0 = no forecast
    int64_t now = 0;                         // UTC seconds
};

class Forecast {
public:
    // The insulin curve's shape: a standard rapid-acting curve. Not a setting: the amount comes from Gluroo.
    static constexpr int DIA_MIN = 300;
    static constexpr int PEAK_MIN = 75;

    void prepare(const ForecastInputs& in) {
        in_ = in;
        // Basal steps are 5 minutes apart, so their weights are the same every time: work them out once.
        for (int k = 0; k < KERNEL_N; k++) kernel_[k] = rate(k * 5 + 2.5f);
        // Bolus insulin still to act by the logged doses, against Gluroo's figure.
        scale_ = 1.0f;
        extraUnits_ = 0;
        if (in_.haveIob && in_.treatments != nullptr) {
            float left = 0;
            const TreatmentBuffer& tb = *in_.treatments;
            for (size_t i = 0; i < tb.size(); i++) {
                const Treatment& tr = tb[i];
                if (tr.insulinCenti && tr.epoch <= in_.now)
                    left += tr.insulinCenti / 100.0f * insulinRemaining((in_.now - tr.epoch) / 60.0f, DIA_MIN, PEAK_MIN);
            }
            const float gluroo = in_.iobCenti / 100.0f;
            if (left >= 0.05f) {
                scale_ = gluroo / left;
            } else {
                scale_ = 0;              // nothing logged is still acting...
                extraUnits_ = gluroo;    // ...so Gluroo's IOB acts as if given now
            }
        }
    }

    const ForecastInputs& inputs() const { return in_; }
    // A forecast needs the profile and Gluroo's IOB: without it the insulin still to act is unknown.
    bool canForecast() const {
        return in_.isf > 0 && in_.carbRatio > 0 && in_.treatments != nullptr && in_.haveIob;
    }

    // Carbs absorbed per hour around `t` (g/h).
    float carbRate(int64_t t) const {
        if (in_.treatments == nullptr) return 0;
        const TreatmentBuffer& tb = *in_.treatments;
        const float dur = (float)in_.carbMinutes, peak = (float)in_.carbPeakMin;
        float left0 = 0, left1 = 0;
        for (size_t i = 0; i < tb.size(); i++) {
            const Treatment& tr = tb[i];
            if (!tr.carbs || t - tr.epoch > (int64_t)in_.carbMinutes * 60 + 300 || tr.epoch > t + 300) continue;
            left0 += tr.carbs * (tr.epoch > t - 300 ? 1.0f : insulinRemaining((t - 300 - tr.epoch) / 60.0f, dur, peak));
            left1 += tr.carbs * insulinRemaining((t + 300 - tr.epoch) / 60.0f, dur, peak);
        }
        return (left0 - left1) * 6.0f;
    }

    // Insulin acting at `t` (u/h): boluses plus basal delivered above or below the schedule. Up to now the
    // boluses as logged; after now scaled to Gluroo's IOB.
    float insulinActivity(int64_t t) const {
        float total = 0;
        const bool future = t > in_.now;
        if (in_.treatments != nullptr) {
            const TreatmentBuffer& tb = *in_.treatments;
            float bolus = 0;
            for (size_t i = 0; i < tb.size(); i++) {
                const Treatment& tr = tb[i];
                if (tr.insulinCenti) bolus += tr.insulinCenti / 100.0f * rate((t - tr.epoch) / 60.0f);
            }
            total += future ? bolus * scale_ : bolus;
        }
        if (future && extraUnits_ != 0) total += extraUnits_ * rate((t - in_.now) / 60.0f);
        if (in_.schedCenti != nullptr && in_.basals != nullptr && !in_.basals->empty()) {
            for (int k = 0; k < KERNEL_N; k++) {  // 5-minute basal steps over the action time
                const int64_t tau = t - (int64_t)(k * 5 * 60 + 150);
                if (tau > in_.now) continue;  // the future: the schedule is assumed
                const int d = in_.basals->centiAt(tau);
                if (d < 0) continue;
                total += (d - scheduledCenti(tau)) / 100.0f * 5 / 60 * kernel_[k];
            }
        }
        return total;
    }

    // Carbs absorbed minus carbs covered by insulin acting, g/h. Positive pushes BG up.
    float netRate(int64_t t) const {
        return carbRate(t) - (in_.carbRatio > 0 ? insulinActivity(t) * in_.carbRatio : 0);
    }

    // BG at `until`, stepping 5 minutes at a time from the reading `from`. Clamped to 39-401.
    float at(const Reading& from, int64_t until) const {
        const float perGram = (float)in_.isf / in_.carbRatio;
        float bg = from.mgdl;
        for (int64_t t = from.epoch + 300; t <= until + 299; t += 300) {
            bg += netRate(t - 150) * (5.0f / 60.0f) * perGram;
            if (bg < 39) bg = 39;
            if (bg > 401) bg = 401;
        }
        return bg;
    }

    // When the active boluses and carbs will have finished: the latest bolus + the curve's length or carb
    // entry + absorption time still in the future. 0 when nothing is active.
    int64_t activeUntil() const {
        if (in_.treatments == nullptr) return 0;
        int64_t until = 0;
        for (size_t i = 0; i < in_.treatments->size(); i++) {
            const Treatment& t = (*in_.treatments)[i];
            if (t.insulinCenti && t.epoch + (int64_t)DIA_MIN * 60 > until) until = t.epoch + (int64_t)DIA_MIN * 60;
            if (t.carbs && t.epoch + (int64_t)in_.carbMinutes * 60 > until) until = t.epoch + (int64_t)in_.carbMinutes * 60;
        }
        return until > in_.now ? until : 0;
    }

    int scheduledCenti(int64_t utc) const {
        if (in_.schedCenti == nullptr) return 0;
        const int64_t local = utc + in_.utcOffset;
        return in_.schedCenti[(int)((((local % 86400) + 86400) % 86400) / 1800)];
    }

private:
    // Fraction of a dose acting per hour, m minutes after it was given.
    float rate(float m) const {
        if (m < 0 || m > DIA_MIN) return 0.0f;
        return (insulinRemaining(m - 5, DIA_MIN, PEAK_MIN) - insulinRemaining(m + 5, DIA_MIN, PEAK_MIN)) * 6.0f;
    }

    static constexpr int KERNEL_N = DIA_MIN / 5;
    ForecastInputs in_;
    float kernel_[KERNEL_N];
    float scale_ = 1.0f;      // future bolus activity x this = Gluroo's IOB
    float extraUnits_ = 0;    // Gluroo's IOB with no logged bolus behind it
};
