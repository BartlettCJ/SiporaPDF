#pragma once

#include <vector>

namespace ultra {

struct OverviewSpread {
    int left = 0;
    int right = 0;
    bool centered = false;
    double height = 0;
};

struct OverviewFit {
    double zoom;
    int columns;
};

struct OverviewLayout {
    Size size;
    std::vector<Rect> pages;
};

int OverviewSpreadIndex(int page, bool book);
int OverviewFirstPage(int spread, bool book);

class OverviewGrid {
  public:
    OverviewGrid(const std::vector<SizeF>& pages, bool book);

    int Columns(double zoom, int width, int gap) const;
    double FitWidth(int columns, int width, int gap) const;
    OverviewFit FitPage(Size viewport, Size gap, double minZoom, double maxZoom) const;
    Size Measure(double zoom, int columns, Size gap) const;
    OverviewLayout Layout(double zoom, int columns, Size gap, bool rightToLeft) const;

  private:
    std::vector<SizeF> pages;
    std::vector<OverviewSpread> spreads;
    double cellWidth = 0;

    double RowHeight(int first, int columns) const;
};

} // namespace ultra
