/*
 * investment.h - header-only investment growth projector (pure C)
 *
 * All functions are `static inline` so this header can be included
 * directly from a single translation unit with no separate .c file.
 *
 * Growth is specified as a yearly rate but compounded monthly. An optional
 * fixed monthly contribution is added at the end of each month.
 */
#ifndef INVESTMENT_H
#define INVESTMENT_H

#include <math.h>
#include <stddef.h>

/* A single row of the investment projection. */
typedef struct {
    int    month;          /* 1-based month index                        */
    double contribution;   /* contribution added this month              */
    double growth;         /* value gained from growth this month        */
    double value;          /* total value at the end of this month       */
} InvestmentRow;

/*
 * Project the value of an investment after `months` of monthly compounding.
 *
 *   present_value : current amount/value of the investment
 *   annual_growth : projected yearly growth rate as a percent (e.g. 7.0)
 *   monthly_contribution : amount added at the end of each month (may be 0)
 *   months        : number of months to project forward
 */
static inline double investment_future_value(double present_value,
                                             double annual_growth,
                                             double monthly_contribution,
                                             int    months)
{
    if (months <= 0) {
        return present_value;
    }
    double r = (annual_growth / 100.0) / 12.0;
    double value = present_value;
    for (int i = 0; i < months; ++i) {
        value += value * r;        /* monthly compounded growth */
        value += monthly_contribution;
    }
    return value;
}

/*
 * Build the full month-by-month projection.
 *
 *   present_value        : current value of the investment
 *   annual_growth        : projected yearly growth rate as a percent
 *   monthly_contribution : amount added at the end of each month (may be 0)
 *   months               : number of months to project
 *   out                  : caller-provided array of at least `months` rows
 *
 * Returns the number of rows written.
 */
static inline int investment_schedule(double         present_value,
                                      double         annual_growth,
                                      double         monthly_contribution,
                                      int            months,
                                      InvestmentRow *out)
{
    if (months <= 0 || out == NULL) {
        return 0;
    }

    double r     = (annual_growth / 100.0) / 12.0;
    double value = present_value;

    for (int i = 0; i < months; ++i) {
        double growth = value * r;
        value += growth;
        value += monthly_contribution;

        out[i].month        = i + 1;
        out[i].contribution = monthly_contribution;
        out[i].growth       = growth;
        out[i].value        = value;
    }

    return months;
}

#endif /* INVESTMENT_H */
