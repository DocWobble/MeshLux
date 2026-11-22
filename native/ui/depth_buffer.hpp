#pragma once
#include <QImage>
#include <QPointF>
#include <QColor>
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <vector>

// Orthographic rasterization. Larger view-space Z is nearer the viewer.
// Color and picking are written together, so an occluded face cannot be picked.
class DepthBuffer {
public:
    QImage image;
    void reset(int width, int height) {
        image = QImage(width, height, QImage::Format_ARGB32_Premultiplied);
        image.fill(Qt::transparent);
        depth.assign(std::size_t(width) * height, -std::numeric_limits<double>::infinity());
        owner.assign(depth.size(), -1);
    }
    int faceAt(const QPointF& point) const {
        if (!std::isfinite(point.x()) || !std::isfinite(point.y()) ||
            point.x() < 0 || point.y() < 0 ||
            point.x() >= image.width() || point.y() >= image.height()) return -1;
        return owner[std::size_t(int(point.y())) * image.width() + int(point.x())];
    }
    void triangle(const std::array<QPointF, 3>& p, const std::array<double, 3>& z,
                  QRgb color, int face, bool wire = false) {
        for (int i = 0; i < 3; ++i)
            if (!std::isfinite(p[i].x()) || !std::isfinite(p[i].y()) || !std::isfinite(z[i])) return;
        const auto edge = [](const QPointF& a, const QPointF& b, const QPointF& q) {
            return (b.x()-a.x())*(q.y()-a.y())-(b.y()-a.y())*(q.x()-a.x());
        };
        const double area = edge(p[0], p[1], p[2]);
        if (!std::isfinite(area) || std::abs(area) < 1e-12 || image.isNull()) return;
        // Clip in floating point before converting to integer pixel bounds.
        const double left = std::max(0., std::min({p[0].x(), p[1].x(), p[2].x()}));
        const double right = std::min(double(image.width()-1), std::max({p[0].x(), p[1].x(), p[2].x()}));
        const double top = std::max(0., std::min({p[0].y(), p[1].y(), p[2].y()}));
        const double bottom = std::min(double(image.height()-1), std::max({p[0].y(), p[1].y(), p[2].y()}));
        if (left > right || top > bottom) return;
        std::array<double, 3> altitude{};
        if (wire) for (int i=0; i<3; ++i) {
            const auto d = p[(i+2)%3]-p[(i+1)%3];
            altitude[i] = std::abs(area)/std::hypot(d.x(), d.y());
        }
        for (int y=int(top); y<=int(bottom); ++y) {
            auto* pixels = reinterpret_cast<QRgb*>(image.scanLine(y));
            for (int x=int(left); x<=int(right); ++x) {
                const QPointF q(x+.5, y+.5);
                const double a=edge(p[1],p[2],q)/area;
                const double b=edge(p[2],p[0],q)/area;
                const double c=1-a-b;
                if (a < -1e-10 || b < -1e-10 || c < -1e-10) continue;
                const double value=a*z[0]+b*z[1]+c*z[2];
                const auto index=std::size_t(y)*image.width()+x;
                if (value <= depth[index]) continue;
                depth[index]=value;
                owner[index]=face;
                pixels[x]=(wire && std::min({a*altitude[0],b*altitude[1],c*altitude[2]}) < .6)
                    ? qRgb(57,69,77) : color;
            }
        }
    }
private:
    std::vector<double> depth;
    std::vector<int> owner;
};
