#pragma once
#include "wardrobe/cloth.h"
namespace deylam {
// A split train sewn from five panels: front, side, back, side and front. The side panels hang
// under their neighbours. Each panel has its own nodes in the cloth simulation.
inline constexpr int trainSheets = 5;
struct TrainSheet {
    int first, columns; // Columns of the simulation.
    int spans;          // Columns of the mesh.
};
inline constexpr std::array<TrainSheet, trainSheets> trainPanels{
    {{0, 3, 26}, {3, 3, 28}, {6, 5, 44}, {11, 3, 28}, {14, 3, 26}}};
inline constexpr int trainSpans = 26, trainColumns = 17, trainRows = 5;
static_assert(trainColumns * trainRows <= clothLimit);

bool panelTrain(const QJsonObject &outfit);
// Where a point of the pattern lies: its panel, how far across it and how far down.
struct PatternPoint {
    int sheet;
    float u, down;
};
// The mesh, its trims, their weights and the simulation all read the same cut.
class TrainCut {
  public:
    explicit TrainCut(const QJsonObject &outfit);
    QList<PatchGrid> pattern() const;
    PatternPoint at(const PatchGrid &, float u, float v) const;
    // Length of the cloth at u, in thousandths.
    float length(int sheet, float u) const;
    // Turn around the body, from the front slit (0) back to it (1).
    float turn(const PatternPoint &) const;
    // Distance over the side panels, in thousandths.
    float lift(const PatternPoint &) const;

  private:
    enum class Back { Vee, Straight, Split } back = Back::Vee;
    float total, points, opening, steps, border;
    float share(int sheet, float u) const;
};
// Outer points of the cloth and of the seams at the end of its piping.
int trainClothPoints();
int trainSeamPoints();
} // namespace deylam
