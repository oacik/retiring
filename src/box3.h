/*
 * box3.h - header-only Dutch Box 3 wealth-tax estimator (pure C)
 *
 * Box 3 taxes a *deemed* return on net wealth above a tax-free allowance
 * (heffingsvrij vermogen). Only Box 3 assets count here: the investment
 * portfolio. An owner-occupied primary residence and its mortgage belong to
 * Box 1, so the house is intentionally excluded by the caller.
 *
 * The figures below are 2026 estimates used as a stand-in for future years,
 * since actual rates are published yearly and cannot be predicted. Adjust
 * them here if newer official numbers are known.
 */
#ifndef BOX3_H
#define BOX3_H

/* Tax-free allowance per person (heffingsvrij vermogen), in euros. */
#define BOX3_ALLOWANCE_PER_PERSON 57684.0

/* Deemed yearly return on investments (overige bezittingen), percent. */
#define BOX3_DEEMED_RETURN_PCT 5.88

/* Flat tax rate applied to the deemed return, percent. */
#define BOX3_TAX_RATE_PCT 36.0

/*
 * Annual Box 3 tax due on a given amount of Box 3 wealth.
 *
 *   wealth    : total Box 3 assets (e.g. investment value)
 *   persons   : number of fiscal partners sharing the allowance
 *               (1 = single, 2 = married/registered couple)
 */
static inline double box3_annual_tax(double wealth, int persons)
{
    double allowance = BOX3_ALLOWANCE_PER_PERSON * (double)persons;
    double taxable = wealth - allowance;
    if (taxable <= 0.0) {
        return 0.0;
    }
    double deemed = taxable * (BOX3_DEEMED_RETURN_PCT / 100.0);
    return deemed * (BOX3_TAX_RATE_PCT / 100.0);
}

#endif /* BOX3_H */
