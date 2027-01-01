#include "references/intelligence.h"
#include "anatomy/anatomy.h"
#include <random>

namespace deylam {
// Project landmarks from the two neutral cages through the same morph field
// that deforms the full-resolution body. Lengths are relative to stature.
Measurements projections(bool female, const J &params) {
    Anatomy a;
    a.height = 1.8f;
    a.params = params;
    a.params["height"] = 180;
    auto at = [&](float x, float y, float z = 0) { return bodyLandmark(a, {x, y, z}) / 1.8f; };
    auto width = [&](float radius, float y) { return 2 * at(radius, y).x(); };
    auto depth = [&](float radius, float y, float relief) {
        if (female)
            radius *= .9f;
        return at(0, y, radius + relief).z() - at(0, y, -radius).z();
    };
    return {1 - at(0, 1548).y(),
            1 - at(0, 895).y(),
            width(female ? 168 : 200, 1450),
            width(female ? 156 : 182, 1365),
            width(female ? 112 : 135, 1165),
            width(female ? 184 : 174, 985),
            depth(112, 1365, female ? 27 : 12),
            depth(90, 1165, 0),
            depth(116, 985, 0)};
}
namespace {
constexpr int inputs = 9, outputs = 7;
constexpr double defaults[]{8, 50, 100, 100, 100, 100, 100};
constexpr int targets[]{1, 2, 3, 4, 5, 6, 8};
constexpr double noise[]{.006, .008, .016, .015, .007, .008, .010, .008, .011};
struct Regressor {
    Measurements center;
    double coefficients[inputs][outputs]{};
    explicit Regressor(bool female) {
        J values{{"height", 180}, {"arms", 100}};
        for (int k = 0; k < outputs; k++)
            values[controls[targets[k]].key] = defaults[k];
        center = projections(female, values);
        // Supervised ridge regression. Synthetic, paired views keep labels
        // exact; independent contour noise regularizes uncertain landmarks.
        std::mt19937 random(female ? 3247 : 2543);
        std::normal_distribution<double> jitter(0, 1);
        double gram[inputs][inputs + outputs]{};
        for (int row = 0; row < 1024; row++) {
            double y[outputs];
            for (int k = 0; k < outputs; k++) {
                const auto &c = controls[targets[k]];
                auto value = std::uniform_real_distribution<double>(c.min, c.max)(random);
                values[c.key] = value;
                y[k] = value - defaults[k];
            }
            auto x = projections(female, values);
            for (int i = 0; i < inputs; i++)
                x[i] = (x[i] - center[i]) / noise[i] + jitter(random);
            for (int i = 0; i < inputs; i++) {
                for (int j = 0; j < inputs; j++)
                    gram[i][j] += x[i] * x[j];
                for (int j = 0; j < outputs; j++)
                    gram[i][inputs + j] += x[i] * y[j];
            }
        }
        for (int i = 0; i < inputs; i++)
            gram[i][i] += 32;
        // The regularized Gram matrix is positive definite.
        for (int i = 0; i < inputs; i++) {
            double pivot = gram[i][i];
            for (auto &v : gram[i])
                v /= pivot;
            for (int j = 0; j < inputs; j++) {
                if (i == j)
                    continue;
                double scale = gram[j][i];
                for (int k = 0; k < inputs + outputs; k++)
                    gram[j][k] -= scale * gram[i][k];
            }
        }
        for (int i = 0; i < inputs; i++)
            for (int k = 0; k < outputs; k++)
                coefficients[i][k] = gram[i][inputs + k];
    }
};
const Regressor &model(bool female) {
    if (female) {
        static const Regressor f(true);
        return f;
    }
    static const Regressor m(false);
    return m;
}
} // namespace
J estimateBody(bool female, const Measurements &x) {
    const auto &reg = model(female);
    J result;
    for (int k = 0; k < outputs; k++) {
        auto &c = controls[targets[k]];
        double value = defaults[k];
        for (int i = 0; i < inputs; i++)
            value += reg.coefficients[i][k] * std::clamp((x[i] - reg.center[i]) / noise[i], -6., 6.);
        result[c.key] = std::clamp(std::round(value / c.step) * c.step, c.min, c.max);
    }
    return result;
}
} // namespace deylam
