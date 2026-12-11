#include "utils/BaseUtil.h"
#include "UltraOverview.h"

#include <cmath>

namespace ultra {

int OverviewSpreadIndex(int page, bool book) {
    return (book ? page : page - 1) / 2;
}

int OverviewFirstPage(int spread, bool book) {
    return book ? std::max(1, 2 * spread) : 1 + 2 * spread;
}

OverviewGrid::OverviewGrid(const std::vector<SizeF>& pageSizes, bool book) : pages(pageSizes) {
    const int pageCount = (int)pages.size();
    const int spreadCount = OverviewSpreadIndex(pageCount, book) + 1;
    spreads.reserve(spreadCount);
    double normalWidth = 0;
    for (int i = 0; i < spreadCount; ++i) {
        const int first = OverviewFirstPage(i, book);
        const int left = book && i == 0 ? 0 : first;
        const int right = left == 0 ? first : (first < pageCount ? first + 1 : 0);
        const SizeF lhs = left ? pages[left - 1] : SizeF();
        const SizeF rhs = right ? pages[right - 1] : SizeF();
        spreads.push_back({left, right, false, std::max(lhs.dy, rhs.dy)});
        if (left && right) {
            normalWidth = std::max(normalWidth, (double)std::max(lhs.dx, rhs.dx));
        }
    }

    if (normalWidth == 0 && pageCount > 1) {
        normalWidth = std::min(pages[0].dx, pages[1].dx);
    }
    for (auto& spread : spreads) {
        const double left = spread.left ? pages[spread.left - 1].dx : 0;
        const double right = spread.right ? pages[spread.right - 1].dx : 0;
        const double width = std::max(left, right);
        const double singleLimit = pageCount == 1 ? spread.height : normalWidth;
        spread.centered = (spread.left == 0 || spread.right == 0) && width > singleLimit;
        // A central gutter needs equal space on both sides, even with unequal pages.
        cellWidth = std::max(cellWidth, spread.centered ? width : 2 * width);
    }
}

int OverviewGrid::Columns(double zoom, int width, int gap) const {
    const double cell = cellWidth * zoom + gap;
    const double fits = (width + (double)gap) / cell;
    // The same width calculation is used for Fit Width. Allow floating-point roundoff at an exact fit.
    return (int)std::clamp(fits + 1e-6, 1.0, (double)spreads.size());
}

double OverviewGrid::FitWidth(int columns, int width, int gap) const {
    return (width - (columns - 1.0) * gap) / (columns * cellWidth);
}

double OverviewGrid::RowHeight(int first, int columns) const {
    double height = 0;
    const int end = std::min(first + columns, (int)spreads.size());
    for (int i = first; i < end; ++i) {
        height = std::max(height, spreads[i].height);
    }
    return height;
}

OverviewFit OverviewGrid::FitPage(Size viewport, Size gap, double minZoom, double maxZoom) const {
    const int count = (int)spreads.size();
    const int maxColumns = Columns(minZoom, viewport.dx, gap.dx);
    OverviewFit best{minZoom, maxColumns};
    for (int columns = maxColumns; columns >= 1; --columns) {
        const double widthZoom = FitWidth(columns, viewport.dx, gap.dx);
        const int rows = 1 + (count - 1) / columns;
        const double heightLeft = viewport.dy - (rows - 1.0) * gap.dy;
        if (heightLeft <= 0 || widthZoom <= best.zoom) {
            continue;
        }
        double pageHeight = 0;
        for (int first = 0; first < count; first += columns) {
            pageHeight += RowHeight(first, columns);
        }
        const double zoom = std::min({widthZoom, heightLeft / pageHeight, maxZoom});
        if (zoom > best.zoom) {
            best = {zoom, columns};
        }
        if (best.zoom == maxZoom) {
            break;
        }
    }
    return best;
}

// Layout coordinates go into the Win32 scrollbar's signed integer range.
static int OverviewPixel(double value) {
    return (int)std::clamp(std::floor(value + 0.5), 0.0, (double)INT_MAX / 2);
}

Size OverviewGrid::Measure(double zoom, int columns, Size gap) const {
    const int count = (int)spreads.size();
    double height = -gap.dy;
    for (int first = 0; first < count; first += columns) {
        height += RowHeight(first, columns) * zoom + gap.dy;
    }
    return Size(OverviewPixel(columns * cellWidth * zoom + (columns - 1.0) * gap.dx), OverviewPixel(height));
}

OverviewLayout OverviewGrid::Layout(double zoom, int columns, Size gap, bool rightToLeft) const {
    OverviewLayout result{};
    result.pages.resize(pages.size());
    const int count = (int)spreads.size();
    const double cell = cellWidth * zoom;
    const double gridWidth = columns * cell + (columns - 1.0) * gap.dx;
    double y = 0;
    for (int first = 0; first < count; first += columns) {
        const int end = std::min(first + columns, count);
        for (int i = first; i < end; ++i) {
            const auto& spread = spreads[i];
            const double gutter = (i - first) * (cell + gap.dx) + cell / 2;
            for (int page : {spread.left, spread.right}) {
                if (page == 0) {
                    continue;
                }
                const SizeF size = pages[page - 1];
                const double pageWidth = size.dx * zoom;
                double left = gutter;
                double right = gutter;
                if (spread.centered) {
                    left -= pageWidth / 2;
                    right += pageWidth / 2;
                } else if (page == spread.left) {
                    left -= pageWidth;
                } else {
                    right += pageWidth;
                }
                const int pixelX = OverviewPixel(rightToLeft ? gridWidth - right : left);
                const int pixelRight = OverviewPixel(rightToLeft ? gridWidth - left : right);
                const int pixelY = OverviewPixel(y);
                result.pages[page - 1] = Rect(pixelX, pixelY, pixelRight - pixelX,
                                               OverviewPixel(y + size.dy * zoom) - pixelY);
            }
        }
        y += RowHeight(first, columns) * zoom + gap.dy;
    }
    result.size = Size(OverviewPixel(gridWidth), OverviewPixel(y - gap.dy));
    return result;
}

} // namespace ultra
