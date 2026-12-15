/*
 * mortgage.h - header-only mortgage amortization calculator (pure C)
 *
 * All functions are `static inline` so this header can be included
 * directly from a single translation unit with no separate .c file.
 */
#ifndef MORTGAGE_H
#define MORTGAGE_H

#include <math.h>
#include <stddef.h>

/* A single row of the amortization schedule. */
typedef struct {
    int    month;        /* 1-based month index                     */
    double payment;      /* fixed monthly payment                   */
    double interest;     /* interest portion paid this month        */
    double principal;    /* principal portion paid this month       */
    double balance;      /* remaining balance after this payment    */
} MortgageRow;

/*
 * Compute the fixed monthly payment for a standard amortizing loan.
 *
 *   principal     : amount currently owed
 *   annual_rate   : nominal annual interest rate as a percent (e.g. 4.5)
 *   months        : number of remaining monthly payments
 */
static inline double mortgage_monthly_payment(double principal,
                                              double annual_rate,
                                              int    months)
{
    if (months <= 0) {
        return principal;
    }
    double r = (annual_rate / 100.0) / 12.0;
    if (r <= 0.0) {
        return principal / (double)months;
    }
    double f = pow(1.0 + r, (double)months);
    return principal * (r * f) / (f - 1.0);
}

/*
 * Present value (remaining debt) of a stream of `payment` made monthly for
 * `months` more payments at the given nominal annual rate (percent).
 */
static inline double mortgage_present_value(double payment,
                                            double annual_rate,
                                            int    months)
{
    if (months <= 0) {
        return 0.0;
    }
    double r = (annual_rate / 100.0) / 12.0;
    if (r <= 0.0) {
        return payment * (double)months;
    }
    double f = pow(1.0 + r, (double)months);
    return payment * (f - 1.0) / (r * f);
}

/*
 * Build the full amortization schedule.
 *
 *   principal   : remaining mortgage debt to amortize
 *   annual_rate : nominal annual rate as a percent
 *   months      : number of remaining monthly payments
 *   out         : caller-provided array of at least `months` rows
 *
 * Returns the number of rows written.
 */
static inline int mortgage_schedule(double       principal,
                                    double       annual_rate,
                                    int          months,
                                    MortgageRow *out)
{
    if (months <= 0 || out == NULL) {
        return 0;
    }

    double r       = (annual_rate / 100.0) / 12.0;
    double payment = mortgage_monthly_payment(principal, annual_rate, months);
    double balance = principal;

    for (int i = 0; i < months; ++i) {
        double interest  = balance * r;
        double principal_paid = payment - interest;

        balance -= principal_paid;
        if (balance < 0.0) {
            /* final rounding adjustment */
            principal_paid += balance;
            balance = 0.0;
        }

        out[i].month     = i + 1;
        out[i].payment   = payment;
        out[i].interest  = interest;
        out[i].principal = principal_paid;
        out[i].balance   = balance;
    }

    return months;
}

#endif /* MORTGAGE_H */
