// main.cpp - ImGui/ImPlot front-end for the mortgage amortization calculator.
//
// The mortgage math lives entirely in the pure-C header-only "mortgage.h".
// ImGui is a C++ library, so this entry point is compiled as C++.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#include <functional>
#endif

#include "imgui.h"
#include "implot.h"
#include "implot_internal.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"
#include <GLFW/glfw3.h>

extern "C" {
#include "mortgage.h"
#include "investment.h"
#include "box3.h"
}

static void glfw_error_callback(int error, const char *description)
{
    fprintf(stderr, "GLFW Error %d: %s\n", error, description);
}

// All user-adjustable inputs, grouped so they can be cached to disk.
struct Inputs {
    float total_amount   = 300000.0f;
    float interest       = 4.0f;
    int   years          = 30;
    int   rem_years      = 25;
    int   rem_months     = 0;
    float inv_value      = 50000.0f;
    float inv_monthly    = 1000.0f;
    float inv_growth     = 7.0f;
    bool  calc_dividend  = false;
    float div_yield      = 2.0f;
    float house_value    = 350000.0f;
    float house_growth   = 3.0f;
    int   years_to_plot  = 20;
};

static const char *kInputsFile = "inputs.txt";

static std::string serialize_inputs(const Inputs &in)
{
    char buf[1024];
    snprintf(buf, sizeof buf,
             "total_amount %f\n"
             "interest %f\n"
             "years %d\n"
             "rem_years %d\n"
             "rem_months %d\n"
             "inv_value %f\n"
             "inv_monthly %f\n"
             "inv_growth %f\n"
             "calc_dividend %d\n"
             "div_yield %f\n"
             "house_value %f\n"
             "house_growth %f\n"
             "years_to_plot %d\n",
             in.total_amount, in.interest, in.years, in.rem_years,
             in.rem_months, in.inv_value, in.inv_monthly, in.inv_growth,
             in.calc_dividend ? 1 : 0, in.div_yield, in.house_value,
             in.house_growth, in.years_to_plot);
    return buf;
}

static void parse_inputs(Inputs &in, const char *s)
{
    char key[64];
    double val;
    int used;
    while (sscanf(s, "%63s %lf%n", key, &val, &used) == 2) {
        s += used;
        if      (!strcmp(key, "total_amount"))  in.total_amount  = (float)val;
        else if (!strcmp(key, "interest"))      in.interest      = (float)val;
        else if (!strcmp(key, "years"))         in.years         = (int)val;
        else if (!strcmp(key, "rem_years"))     in.rem_years     = (int)val;
        else if (!strcmp(key, "rem_months"))    in.rem_months    = (int)val;
        else if (!strcmp(key, "inv_value"))     in.inv_value     = (float)val;
        else if (!strcmp(key, "inv_monthly"))   in.inv_monthly   = (float)val;
        else if (!strcmp(key, "inv_growth"))    in.inv_growth    = (float)val;
        else if (!strcmp(key, "calc_dividend")) in.calc_dividend = val != 0.0;
        else if (!strcmp(key, "div_yield"))     in.div_yield     = (float)val;
        else if (!strcmp(key, "house_value"))   in.house_value   = (float)val;
        else if (!strcmp(key, "house_growth"))  in.house_growth  = (float)val;
        else if (!strcmp(key, "years_to_plot")) in.years_to_plot = (int)val;
    }
}

#ifdef __EMSCRIPTEN__
// The browser has no persistent file system, so inputs live in localStorage.
EM_JS_DEPS(retiring_storage, "$stringToNewUTF8");

EM_JS(void, js_store_inputs, (const char *s), {
    try { localStorage.setItem('retiring_inputs', UTF8ToString(s)); } catch (e) {}
});

EM_JS(char *, js_load_inputs, (), {
    var s = null;
    try { s = localStorage.getItem('retiring_inputs'); } catch (e) {}
    return s === null ? 0 : stringToNewUTF8(s);
});
#endif

static void save_inputs(const Inputs &in)
{
    std::string s = serialize_inputs(in);
#ifdef __EMSCRIPTEN__
    js_store_inputs(s.c_str());
#else
    FILE *f = fopen(kInputsFile, "w");
    if (!f) return;
    fputs(s.c_str(), f);
    fclose(f);
#endif
}

static void load_inputs(Inputs &in)
{
#ifdef __EMSCRIPTEN__
    char *s = js_load_inputs();
    if (!s) return;
    parse_inputs(in, s);
    free(s);
#else
    FILE *f = fopen(kInputsFile, "r");
    if (!f) return;
    std::string s;
    char buf[256];
    size_t n;
    while ((n = fread(buf, 1, sizeof buf, f)) > 0)
        s.append(buf, n);
    fclose(f);
    parse_inputs(in, s.c_str());
#endif
}

int main(int, char **)
{
    glfwSetErrorCallback(glfw_error_callback);
    if (!glfwInit())
        return 1;

#ifdef __EMSCRIPTEN__
    // WebGL 1 / GLES 2, which ImGui's OpenGL3 backend selects on Emscripten.
    const char *glsl_version = "#version 100";
    glfwWindowHint(GLFW_CLIENT_API, GLFW_OPENGL_ES_API);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 2);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 0);
#else
    const char *glsl_version = "#version 130";
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 0);
#endif

    GLFWwindow *window = glfwCreateWindow(1600, 720,
                                          "Retiring - Mortgage Amortization",
                                          nullptr, nullptr);
    if (!window) {
        glfwTerminate();
        return 1;
    }
    glfwMakeContextCurrent(window);
#ifndef __EMSCRIPTEN__
    glfwSwapInterval(1); // vsync
#endif

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImPlot::CreateContext();
    ImGui::StyleColorsDark();

    ImGui_ImplGlfw_InitForOpenGL(window, true);
#ifdef __EMSCRIPTEN__
    ImGui_ImplGlfw_InstallEmscriptenCallbacks(window, "#canvas");
#endif
    ImGui_ImplOpenGL3_Init(glsl_version);

    // ---- Inputs -------------------------------------------------------------
    // Loaded from disk if a cache exists, otherwise the defaults below apply.
    Inputs in;
    load_inputs(in);
    float &total_amount = in.total_amount;  // original mortgage amount
    float &interest     = in.interest;      // annual rate, percent
    int   &years        = in.years;         // original loan duration, years
    int   &rem_years    = in.rem_years;     // remaining duration, years part
    int   &rem_months   = in.rem_months;    // remaining duration, months part

    // Derived from the inputs.
    float remaining = 300000.0f;    // remaining debt (computed, not input)

    // ---- Investment inputs --------------------------------------------------
    float &inv_value   = in.inv_value;     // current investment value
    float &inv_monthly = in.inv_monthly;   // monthly contribution
    float &inv_growth  = in.inv_growth;    // expected yearly growth, percent

    // ---- House inputs -------------------------------------------------------
    float &house_value  = in.house_value;  // current house value
    float &house_growth = in.house_growth; // expected yearly appreciation, percent

    // ---- Plot options -------------------------------------------------------
    int   &years_to_plot = in.years_to_plot; // how many years after today to project

    // ---- Computed schedule (recomputed on demand) ---------------------------
    std::vector<double> xs, balance, interest_paid, principal_paid;
    std::vector<double> inv_xs, inv_vals;
    std::vector<double> house_xs, house_vals;
    std::vector<double> net_xs, net_vals;
    std::vector<double> worth_xs, worth_vals;
    std::vector<double> box3_xs, box3_vals;
    bool   estimate_box3 = false; // deduct & plot Dutch Box 3 wealth tax
    double plot_end_x = 30.0; // right edge of the x-axis, in years
    bool   refit_plot = true; // auto-fit the y-axis after a recompute

    auto recompute = [&]() {
        int full_months = years * 12;
        if (full_months <= 0) return;
        double payment = mortgage_monthly_payment((double)total_amount,
                                                  (double)interest, full_months);
        std::vector<MortgageRow> rows(full_months);
        int n = mortgage_schedule((double)total_amount, (double)interest,
                                  full_months, rows.data());

        // Sample one point per whole year so the plot and hover snap to
        // integer years. Year 0 is the starting state; interest/principal
        // are summed over each year.
        xs.clear();
        balance.clear();
        interest_paid.clear();
        principal_paid.clear();

        xs.push_back(0.0);
        balance.push_back((double)total_amount);
        interest_paid.push_back(0.0);
        principal_paid.push_back(0.0);
        (void)payment;

        double year_interest = 0.0, year_principal = 0.0;
        for (int i = 0; i < n; ++i) {
            year_interest  += rows[i].interest;
            year_principal += rows[i].principal;
            if ((i + 1) % 12 == 0 || i == n - 1) {
                xs.push_back((i + 1) / 12.0);
                balance.push_back(rows[i].balance);
                interest_paid.push_back(year_interest);
                principal_paid.push_back(year_principal);
                year_interest = year_principal = 0.0;
            }
        }

        // Investment projection: starts today and runs to the end of the
        // mortgage term. Plotted on the same year axis, offset to "today".
        int rem_total = rem_years * 12 + rem_months;
        int elapsed_months = full_months - rem_total;
        double today_x = elapsed_months / 12.0;

        // Projection horizon: `years_to_plot` whole years after today, extended
        // by the fractional-month remainder so it ends on a whole year. Capped
        // at the remaining mortgage term.
        int proj_months = years_to_plot * 12 + rem_months;
        if (proj_months > rem_total) proj_months = rem_total;
        if (proj_months < 1) proj_months = 1;

        inv_xs.clear();
        inv_vals.clear();
        box3_xs.clear();
        box3_vals.clear();
        inv_xs.push_back(today_x);
        inv_vals.push_back((double)inv_value);
        box3_xs.push_back(today_x);
        box3_vals.push_back(0.0);

        // Manual monthly compounding so Box 3 tax can be deducted yearly.
        // (Married couple -> the allowance is shared across 2 partners.)
        double r_inv = (inv_growth / 100.0) / 12.0;
        double inv_cur = (double)inv_value;
        for (int i = 0; i < proj_months; ++i) {
            inv_cur += inv_cur * r_inv;
            inv_cur += (double)inv_monthly;

            // Every sampled point lands on an absolute whole-year boundary.
            if ((elapsed_months + i + 1) % 12 == 0 || i == proj_months - 1) {
                double tax = estimate_box3 ? box3_annual_tax(inv_cur, 2) : 0.0;
                inv_cur -= tax;
                inv_xs.push_back(today_x + (i + 1) / 12.0);
                inv_vals.push_back(inv_cur);
                box3_xs.push_back(today_x + (i + 1) / 12.0);
                box3_vals.push_back(tax);
            }
        }

        // House value projection: appreciates from today (no contributions).
        std::vector<InvestmentRow> hrows(proj_months);
        int hn = investment_schedule((double)house_value, (double)house_growth,
                                     0.0, proj_months, hrows.data());
        house_xs.clear();
        house_vals.clear();
        house_xs.push_back(today_x);
        house_vals.push_back((double)house_value);
        for (int i = 0; i < hn; ++i) {
            if ((elapsed_months + i + 1) % 12 == 0 || i == hn - 1) {
                house_xs.push_back(today_x + (i + 1) / 12.0);
                house_vals.push_back(hrows[i].value);
            }
        }

        // House net equity: house value minus the remaining mortgage debt,
        // sampled at the same from-today whole-year points as the house line.
        net_xs.clear();
        net_vals.clear();
        double start_balance = (elapsed_months > 0)
                                   ? rows[elapsed_months - 1].balance
                                   : (double)total_amount;
        net_xs.push_back(today_x);
        net_vals.push_back((double)house_value - start_balance);
        for (int i = 0; i < hn; ++i) {
            if ((elapsed_months + i + 1) % 12 == 0 || i == hn - 1) {
                double debt = rows[elapsed_months + i].balance;
                net_xs.push_back(today_x + (i + 1) / 12.0);
                net_vals.push_back(hrows[i].value - debt);
            }
        }

        // Net worth: investment value + house net equity, at the same points.
        worth_xs.clear();
        worth_vals.clear();
        for (int i = 0; i < (int)net_xs.size() && i < (int)inv_vals.size(); ++i) {
            worth_xs.push_back(net_xs[i]);
            worth_vals.push_back(inv_vals[i] + net_vals[i]);
        }

        plot_end_x = today_x + proj_months / 12.0;
    };

    // Clamps inputs to valid ranges; returns the remaining duration in months.
    auto sanitize = [&]() -> int {
        if (years < 1)   years = 1;
        if (years > 50)  years = 50;
        if (interest < 0.0f) interest = 0.0f;
        if (rem_years < 0)  rem_years = 0;
        if (rem_months < 0) rem_months = 0;
        if (rem_months > 11) rem_months = 11;
        int total = rem_years * 12 + rem_months;
        if (total < 1) { rem_years = 0; rem_months = 1; total = 1; }
        if (total > years * 12) {
            total = years * 12;
            rem_years  = total / 12;
            rem_months = total % 12;
        }
        if (years_to_plot < 1) years_to_plot = 1;
        if (in.div_yield < 0.0f) in.div_yield = 0.0f;
        return total;
    };
    sanitize();
    recompute();

    // Input group widths from the previous frame, used to wrap groups that won't fit.
    float group_w[6] = {};
    auto begin_group = [&](int i) {
        if (i > 0) {
            const ImGuiStyle &st = ImGui::GetStyle();
            float right_edge = ImGui::GetWindowPos().x + ImGui::GetWindowWidth()
                               - st.WindowPadding.x;
            if (ImGui::GetItemRectMax().x + 20.0f + group_w[i] <= right_edge)
                ImGui::SameLine(0.0f, 20.0f);
            else
                ImGui::Spacing();
        }
        ImGui::BeginGroup();
    };
    auto end_group = [&](int i) {
        ImGui::EndGroup();
        group_w[i] = ImGui::GetItemRectSize().x;
    };

    auto frame = [&]() {
        glfwPollEvents();

        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

#ifndef __EMSCRIPTEN__
        // Browsers reserve these shortcuts (Ctrl+W closes the tab).
        if (ImGui::GetIO().KeyCtrl &&
            (ImGui::IsKeyPressed(ImGuiKey_Q) || ImGui::IsKeyPressed(ImGuiKey_W)))
            glfwSetWindowShouldClose(window, GLFW_TRUE);
#endif

        const ImGuiViewport *vp = ImGui::GetMainViewport();
        ImGui::SetNextWindowPos(vp->WorkPos);
        ImGui::SetNextWindowSize(vp->WorkSize);
        ImGui::Begin("Mortgage Amortization", nullptr,
                     ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize |
                     ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoTitleBar);

        bool dirty = false;
        int rem_total_months = sanitize();

        // Monthly payment is fixed by the original loan terms; the remaining
        // debt is the present value of the remaining payments.
        double payment = mortgage_monthly_payment((double)total_amount,
                                                  (double)interest, years * 12);
        remaining = (float)mortgage_present_value(payment, (double)interest,
                                                  rem_total_months);

        if (ImGui::CollapsingHeader("Inputs", ImGuiTreeNodeFlags_DefaultOpen)) {
        ImGui::PushItemWidth(120.0f);

        begin_group(0);
        ImGui::Text("Mortgage");
        ImGui::Separator();
        dirty |= ImGui::InputFloat("Total mortgage amount", &total_amount, 1000.0f, 10000.0f, "%.2f");
        dirty |= ImGui::InputFloat("Interest rate (%/yr)",  &interest, 0.1f, 1.0f, "%.3f");
        dirty |= ImGui::InputInt  ("Duration (years)",      &years);
        end_group(0);

        begin_group(1);
        ImGui::Text("Remaining duration");
        ImGui::Separator();
        dirty |= ImGui::InputInt("Years##rem",  &rem_years);
        dirty |= ImGui::InputInt("Months##rem", &rem_months);
        end_group(1);

        begin_group(2);
        ImGui::Text("Investment");
        ImGui::Separator();
        dirty |= ImGui::InputFloat("Current value",       &inv_value, 1000.0f, 10000.0f, "%.2f");
        dirty |= ImGui::InputFloat("Monthly contribution", &inv_monthly, 50.0f, 500.0f, "%.2f");
        dirty |= ImGui::InputFloat("Yearly growth (%)",    &inv_growth, 0.1f, 1.0f, "%.2f");
        dirty |= ImGui::Checkbox("Calculate dividend", &in.calc_dividend);
        if (in.calc_dividend)
            dirty |= ImGui::InputFloat("Dividend yield (%/yr)", &in.div_yield, 0.1f, 1.0f, "%.2f");
        end_group(2);

        begin_group(3);
        ImGui::Text("House");
        ImGui::Separator();
        dirty |= ImGui::InputFloat("Current house value",      &house_value, 1000.0f, 10000.0f, "%.2f");
        dirty |= ImGui::InputFloat("Yearly appreciation (%)",  &house_growth, 0.1f, 1.0f, "%.2f");
        end_group(3);

        begin_group(4);
        ImGui::Text("Summary");
        ImGui::Separator();
        ImGui::Text("Monthly payment: %.2f", payment);
        ImGui::Text("Remaining debt:  %.2f", remaining);
        ImGui::Text("Total still to pay: %.2f", payment * rem_total_months);
        ImGui::Text("Remaining interest: %.2f",
                    payment * rem_total_months - remaining);
        end_group(4);

        begin_group(5);
        ImGui::Text("Plot");
        ImGui::Separator();
        dirty |= ImGui::InputInt("Years to plot", &years_to_plot);
        if (ImGui::Button("Refit")) refit_plot = true;
        ImGui::SameLine();
        if (ImGui::Button("Reset to defaults")) {
            in = Inputs{};
            dirty = true;
        }
        dirty |= ImGui::Checkbox("Estimate Box 3", &estimate_box3);
        end_group(5);

        ImGui::PopItemWidth();
        }

        if (dirty) {
            rem_total_months = sanitize();
            recompute();
            refit_plot = true;
            save_inputs(in);
        }

        ImGui::Separator();
        if (refit_plot)
            ImPlot::SetNextAxesToFit();
        if (!xs.empty() &&
            ImPlot::BeginPlot("Financial projection", ImVec2(-1, -1),
                              ImPlotFlags_NoMouseText)) {
            ImPlot::SetupAxes("Years", "Amount");
            ImPlot::SetupAxisLimits(ImAxis_X1, 0.0, plot_end_x, ImPlotCond_Always);
            refit_plot = false;

            // Years are numbered relative to today: the first marked point
            // after today is year 1, 2, 3..., and points before today are
            // -1, -2, ... (today sits in the gap, with no "year 0").
            double today_x = (years * 12 - rem_total_months) / 12.0;
            auto rel_year = [](double x, double t) -> int {
                double r = x - t;
                if (fabs(r) < 1e-6) return 0;
                return (r > 0) ? (int)ceil(r - 1e-9) : (int)floor(r + 1e-9);
            };

            // Whole-year ticks only (no fractional years like 12.5).
            std::vector<double> year_ticks;
            std::vector<std::string> year_lbls;
            std::vector<const char *> year_lbl_ptrs;
            for (int y = 0; y <= (int)(plot_end_x + 0.5); ++y) {
                year_ticks.push_back((double)y);
                year_lbls.push_back(std::to_string(rel_year((double)y, today_x)));
            }
            for (auto &s : year_lbls)
                year_lbl_ptrs.push_back(s.c_str());
            ImPlot::SetupAxisTicks(ImAxis_X1, year_ticks.data(),
                                   (int)year_ticks.size(),
                                   year_lbl_ptrs.data(), false);

            ImPlot::SetNextMarkerStyle(ImPlotMarker_Circle, 6.0f);
            ImPlot::PlotLine("Remaining mortgage debt", xs.data(), balance.data(),
                             (int)xs.size());

            // Investment value, plotted only from today onward.
            if (!inv_xs.empty()) {
                ImPlot::SetNextMarkerStyle(ImPlotMarker_Circle, 6.0f);
                ImPlot::PlotLine("Investment value", inv_xs.data(),
                                 inv_vals.data(), (int)inv_xs.size());
            }

            // House value, plotted only from today onward.
            if (!house_xs.empty()) {
                ImPlot::SetNextMarkerStyle(ImPlotMarker_Circle, 6.0f);
                ImPlot::PlotLine("House value", house_xs.data(),
                                 house_vals.data(), (int)house_xs.size());
            }

            // House net equity (house value - remaining debt), from today on.
            if (!net_xs.empty()) {
                ImPlot::SetNextMarkerStyle(ImPlotMarker_Circle, 6.0f);
                ImPlot::PlotLine("House net equity", net_xs.data(),
                                 net_vals.data(), (int)net_xs.size());
            }

            // Net worth (investment + house net equity), from today onward.
            if (!worth_xs.empty()) {
                ImPlot::SetNextMarkerStyle(ImPlotMarker_Circle, 6.0f);
                ImPlot::PlotLine("Net worth", worth_xs.data(),
                                 worth_vals.data(), (int)worth_xs.size());
            }

            // Box 3 tax due per year, only when the estimate is enabled.
            if (estimate_box3 && !box3_xs.empty()) {
                ImPlot::SetNextMarkerStyle(ImPlotMarker_Circle, 6.0f);
                ImPlot::PlotLine("Box 3 tax", box3_xs.data(),
                                 box3_vals.data(), (int)box3_xs.size());
            }

            // Solid vertical line marking "today" (elapsed = total - remaining).
            ImPlot::SetNextLineStyle(ImVec4(1.0f, 0.4f, 0.4f, 1.0f), 2.0f);
            double today_xs[2] = {today_x, today_x};
            ImPlot::PlotInfLines("Today", today_xs, 1);

            // Show a tooltip only when hovering near a marked (yearly) point.
            if (ImPlot::IsPlotHovered()) {
                bool tip_shown = false;
                // A line's tooltip is suppressed when it's hidden via legend.
                auto line_shown = [](const char *label) {
                    ImPlotItem *it = ImPlot::GetItem(label);
                    return it == nullptr || it->Show;
                };
                ImPlotPoint mouse = ImPlot::GetPlotMousePos();
                int nearest = (int)(mouse.x + 0.5);
                if (line_shown("Remaining mortgage debt") &&
                    nearest >= 0 && nearest < (int)xs.size()) {
                    ImVec2 sp = ImPlot::PlotToPixels(xs[nearest],
                                                     balance[nearest]);
                    ImVec2 mp = ImGui::GetMousePos();
                    float dx = sp.x - mp.x, dy = sp.y - mp.y;
                    if (dx * dx + dy * dy < 15.0f * 15.0f) {
                        ImGui::BeginTooltip();
                        ImGui::Text("Year %d", rel_year(xs[nearest], today_x));
                        ImGui::Text("Balance: %.2f", balance[nearest]);
                        if (nearest > 0) {
                            ImGui::Separator();
                            ImGui::Text("Per month (avg) in year %d:",
                                        rel_year(xs[nearest], today_x));
                            ImGui::Text("  Principal: %.2f",
                                        principal_paid[nearest] / 12.0);
                            ImGui::Text("  Interest:  %.2f",
                                        interest_paid[nearest] / 12.0);
                        }
                        ImGui::EndTooltip();
                        tip_shown = true;
                    }
                }

                // Tooltip for the investment line's point markers.
                for (int i = 0; !tip_shown && line_shown("Investment value") &&
                                i < (int)inv_xs.size(); ++i) {
                    ImVec2 sp = ImPlot::PlotToPixels(inv_xs[i], inv_vals[i]);
                    ImVec2 mp = ImGui::GetMousePos();
                    float dx = sp.x - mp.x, dy = sp.y - mp.y;
                    if (dx * dx + dy * dy < 15.0f * 15.0f) {
                        ImGui::BeginTooltip();
                        ImGui::Text("Year %d", rel_year(inv_xs[i], today_x));
                        ImGui::Text("Investment value: %.2f", inv_vals[i]);
                        if (in.calc_dividend)
                            ImGui::Text("Monthly dividend: %.2f",
                                        inv_vals[i] * in.div_yield / 100.0 / 12.0);
                        ImGui::EndTooltip();
                        tip_shown = true;
                        break;
                    }
                }

                // Tooltip for the house line's point markers.
                for (int i = 0; !tip_shown && line_shown("House value") &&
                                i < (int)house_xs.size(); ++i) {
                    ImVec2 sp = ImPlot::PlotToPixels(house_xs[i], house_vals[i]);
                    ImVec2 mp = ImGui::GetMousePos();
                    float dx = sp.x - mp.x, dy = sp.y - mp.y;
                    if (dx * dx + dy * dy < 15.0f * 15.0f) {
                        ImGui::BeginTooltip();
                        ImGui::Text("Year %d", rel_year(house_xs[i], today_x));
                        ImGui::Text("House value: %.2f", house_vals[i]);
                        ImGui::EndTooltip();
                        tip_shown = true;
                        break;
                    }
                }

                // Tooltip for the house net equity line's point markers.
                for (int i = 0; !tip_shown && line_shown("House net equity") &&
                                i < (int)net_xs.size(); ++i) {
                    ImVec2 sp = ImPlot::PlotToPixels(net_xs[i], net_vals[i]);
                    ImVec2 mp = ImGui::GetMousePos();
                    float dx = sp.x - mp.x, dy = sp.y - mp.y;
                    if (dx * dx + dy * dy < 15.0f * 15.0f) {
                        ImGui::BeginTooltip();
                        ImGui::Text("Year %d", rel_year(net_xs[i], today_x));
                        ImGui::Text("House net equity: %.2f", net_vals[i]);
                        ImGui::EndTooltip();
                        tip_shown = true;
                        break;
                    }
                }

                // Tooltip for the net worth line's point markers.
                for (int i = 0; !tip_shown && line_shown("Net worth") &&
                                i < (int)worth_xs.size(); ++i) {
                    ImVec2 sp = ImPlot::PlotToPixels(worth_xs[i], worth_vals[i]);
                    ImVec2 mp = ImGui::GetMousePos();
                    float dx = sp.x - mp.x, dy = sp.y - mp.y;
                    if (dx * dx + dy * dy < 15.0f * 15.0f) {
                        ImGui::BeginTooltip();
                        ImGui::Text("Year %d", rel_year(worth_xs[i], today_x));
                        ImGui::Text("Net worth: %.2f", worth_vals[i]);
                        // worth_vals[i] shares its index with inv_vals[i].
                        if (in.calc_dividend && i < (int)inv_vals.size())
                            ImGui::Text("Monthly dividend: %.2f",
                                        inv_vals[i] * in.div_yield / 100.0 / 12.0);
                        ImGui::EndTooltip();
                        tip_shown = true;
                        break;
                    }
                }

                // Tooltip for the Box 3 tax line's point markers.
                for (int i = 0; !tip_shown && estimate_box3 &&
                                line_shown("Box 3 tax") &&
                                i < (int)box3_xs.size(); ++i) {
                    ImVec2 sp = ImPlot::PlotToPixels(box3_xs[i], box3_vals[i]);
                    ImVec2 mp = ImGui::GetMousePos();
                    float dx = sp.x - mp.x, dy = sp.y - mp.y;
                    if (dx * dx + dy * dy < 15.0f * 15.0f) {
                        ImGui::BeginTooltip();
                        ImGui::Text("Year %d", rel_year(box3_xs[i], today_x));
                        ImGui::Text("Box 3 tax: %.2f", box3_vals[i]);
                        ImGui::EndTooltip();
                        tip_shown = true;
                        break;
                    }
                }
            }
            ImPlot::EndPlot();
        }

        ImGui::End();

        ImGui::Render();
        int w, h;
        glfwGetFramebufferSize(window, &w, &h);
        glViewport(0, 0, w, h);
        glClearColor(0.10f, 0.10f, 0.12f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

        glfwSwapBuffers(window);
    };

#ifdef __EMSCRIPTEN__
    // With simulate_infinite_loop=true main() never returns, so captured locals stay valid.
    static std::function<void()> s_frame;
    s_frame = frame;
    emscripten_set_main_loop([] { s_frame(); }, 0, true);
#else
    while (!glfwWindowShouldClose(window))
        frame();
#endif

    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImPlot::DestroyContext();
    ImGui::DestroyContext();
    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}
