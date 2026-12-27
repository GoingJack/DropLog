#include "art.h"

#include <QPainterPath>
#include <QPixmapCache>
#include <QRandomGenerator>
#include <cmath>

namespace dl::art
{
namespace
{
void drawGlyph(QPainter &p, Symbol glyph, QColor color)
{
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(color, 1.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    auto line = [&](QPolygonF pts) { p.drawPolyline(pts); };
    auto circle = [&](int x, int y, int r) { p.drawEllipse(QPointF(x, y), r, r); };
    switch (glyph) {
    case Symbol::Search:
        circle(10, 10, 7);
        p.drawLine(15, 15, 21, 21);
        break;
    case Symbol::Key:
        circle(8, 8, 5);
        line({{11.7, 11.7}, {21, 21}});
        line({{18, 18}, {21, 15}});
        line({{15, 15}, {17, 13}});
        break;
    case Symbol::Archive:
        p.drawRoundedRect(QRectF(3, 4, 18, 5), 1, 1);
        line({{5, 9}, {5, 20}, {19, 20}, {19, 9}});
        p.drawLine(10, 13, 14, 13);
        break;
    case Symbol::Favorite:
        line({{12, 2},
              {15, 8.4},
              {22, 9.3},
              {17, 14.2},
              {18.4, 21.5},
              {12, 18},
              {5.6, 21.5},
              {7, 14.2},
              {2, 9.3},
              {9, 8.4},
              {12, 2}});
        break;
    case Symbol::Refresh:
        p.drawArc(QRectF(3.5, 3.5, 17, 17), 34 * 16, 280 * 16);
        line({{19.5, 3}, {19.5, 8.5}, {14, 8.5}});
        break;
    case Symbol::Export:
        line({{12, 2.5}, {12, 15}});
        line({{7.5, 11}, {12, 15.5}, {16.5, 11}});
        line({{3.5, 15}, {3.5, 20.5}, {20.5, 20.5}, {20.5, 15}});
        break;
    case Symbol::Cancel:
        p.drawRoundedRect(QRectF(5, 5, 14, 14), 2, 2);
        break;
    case Symbol::Sample:
        p.drawRoundedRect(QRectF(3, 3, 18, 18), 4, 4);
        p.drawPolygon(QPolygonF{{10, 8}, {16, 12}, {10, 16}});
        break;
    case Symbol::Back:
        line({{10, 5}, {3, 12}, {10, 19}});
        p.drawLine(4, 12, 21, 12);
        break;
    case Symbol::Close:
        p.drawLine(5, 5, 19, 19);
        p.drawLine(5, 19, 19, 5);
        break;
    case Symbol::Profile:
        circle(12, 8, 4);
        p.drawArc(QRectF(4, 14, 16, 14), 0, 180 * 16);
        break;
    case Symbol::Delete:
        line({{5, 7}, {6.5, 21}, {17.5, 21}, {19, 7}});
        line({{3, 6}, {21, 6}});
        line({{9, 6}, {9, 3}, {15, 3}, {15, 6}});
        p.drawLine(10, 10, 10, 17);
        p.drawLine(14, 10, 14, 17);
        break;
    case Symbol::Copy:
        p.drawRoundedRect(QRectF(8, 8, 13, 13), 2, 2);
        line({{5, 16}, {3, 16}, {3, 3}, {16, 3}, {16, 5}});
        break;
    case Symbol::Arrow:
        line({{9, 6}, {15, 12}, {9, 18}});
        break;
    case Symbol::ArrowDown:
        line({{6, 9}, {12, 15}, {18, 9}});
        break;
    case Symbol::Check:
        line({{4, 12}, {10, 18}, {20, 6}});
        break;
    case Symbol::Help:
        circle(12, 12, 9);
        p.drawArc(QRectF(9, 7, 6, 6), 0, 180 * 16);
        line({{15, 10}, {14.5, 11.5}, {12, 13}, {12, 14}});
        p.drawPoint(12, 17);
        break;
    case Symbol::Eye:
        line({{2, 12}, {6, 7}, {12, 5}, {18, 7}, {22, 12}, {18, 17}, {12, 19}, {6, 17}, {2, 12}});
        circle(12, 12, 3);
        break;
    case Symbol::Trophy:
        line({{6, 4}, {18, 4}, {17, 11}, {14, 15}, {10, 15}, {7, 11}, {6, 4}});
        line({{6, 6}, {2, 6}, {3, 10}, {7, 12}});
        line({{18, 6}, {22, 6}, {21, 10}, {17, 12}});
        p.drawLine(12, 15, 12, 20);
        p.drawLine(8, 21, 16, 21);
        break;
    case Symbol::Filter:
        line({{3, 5}, {21, 5}, {14, 13}, {14, 19}, {10, 21}, {10, 13}, {3, 5}});
        break;
    case Symbol::Time:
        circle(12, 12, 9);
        line({{12, 6}, {12, 12}, {16, 14}});
        break;
    case Symbol::More:
        for (int x : {5, 12, 19})
            circle(x, 12, 1);
        break;
    }
}

void parachute(QPainter &p, QColor shade, QColor light)
{
    p.setPen(Qt::NoPen);
    p.setBrush(light);
    QPainterPath canopy;
    canopy.moveTo(2, 15);
    canopy.cubicTo(3, -2, 29, -2, 30, 15);
    canopy.quadTo(26, 12, 23, 15);
    canopy.quadTo(16, 11, 9, 15);
    canopy.quadTo(5, 12, 2, 15);
    p.drawPath(canopy);
    p.setBrush(shade);
    QPainterPath fold;
    fold.moveTo(9, 15);
    fold.quadTo(9, 6, 16, 2.4);
    fold.quadTo(11.5, 7, 11.8, 14.2);
    fold.moveTo(23, 15);
    fold.quadTo(23, 6, 16, 2.4);
    fold.quadTo(20.5, 7, 20.2, 14.2);
    p.drawPath(fold);
    p.setPen(QPen(light, 1.35, Qt::SolidLine, Qt::RoundCap));
    for (int x : {4, 10, 22, 28})
        p.drawLine(x, 16, x < 16 ? 13 : 19, 24);
    p.setPen(Qt::NoPen);
    p.setBrush(light);
    p.drawRoundedRect(QRectF(11.5, 23, 9, 7.5), 1.1, 1.1);
    p.setBrush(shade);
    p.drawRect(QRectF(15.2, 23, 1.6, 4));
}

struct Theme {
    QColor sky, glow, rock, pine;
    bool trees;
};
Theme palette(const QString &map)
{
    if (map == "Desert_Main" || map == "Summerland_Main")
        return {"#834940", "#ffc678", "#ae5843", "#421f31", false};
    if (map == "DihorOtok_Main")
        return {"#4372a3", "#e6f6ff", "#6484a6", "#192b4b", true};
    if (map == "Tiger_Main" || map == "Chimera_Main")
        return {"#875962", "#ffc479", "#b56145", "#3d2636", true};
    if (map == "Savage_Main" || map == "Kiki_Main")
        return {"#377d80", "#f3ed9a", "#408774", "#0d3c40", true};
    if (map == "Neon_Main" || map == "Heaven_Main")
        return {"#5d659b", "#ffb8ab", "#896398", "#272745", false};
    return {"#47728b", "#ffdc91", "#517572", "#152f3a", true};
}

QColor mix(QColor a, QColor b, double x)
{
    return QColor::fromRgbF(a.redF() * (1 - x) + b.redF() * x, a.greenF() * (1 - x) + b.greenF() * x,
                            a.blueF() * (1 - x) + b.blueF() * x);
}

void paintScene(QPainter &p, const QString &map, bool tiny)
{
    // Hand-drawn procedural landscape; no game screenshots or map assets.
    const auto t = palette(map);
    quint32 seed = 21;
    for (const auto c : map)
        seed = seed * 31 + c.unicode();
    QRandomGenerator rand(seed);
    auto noise = [&]() { return rand.generateDouble(); };
    QLinearGradient sky(0, 0, 0, 155);
    sky.setColorAt(0, t.sky);
    sky.setColorAt(.69, t.glow);
    sky.setColorAt(1, t.rock);
    p.fillRect(QRectF(0, 0, 400, 200), sky);
    p.setPen(Qt::NoPen);
    const QPointF sun(tiny ? 235 : 294, 68);
    QRadialGradient halo(sun, 100);
    halo.setColorAt(0, QColor(255, 236, 165, 166));
    halo.setColorAt(1, QColor(255, 237, 131, 0));
    p.setBrush(halo);
    p.drawEllipse(sun, 100, 100);
    p.setBrush(QColor(255, 247, 211));
    p.drawEllipse(sun, tiny ? 33 : 24, tiny ? 33 : 24);
    for (int i = 0; i < 35; ++i) {
        const qreal y = noise() * 55 + 26;
        p.setBrush(QColor(255, 244, 207, int(24 + noise() * 50)));
        p.drawEllipse(QRectF(noise() * 425 - 45, y, noise() * 94 + 7, noise() * 2.1 + .5));
    }
    for (int layer = 0; layer < 5; ++layer) {
        const double phase = noise() * 6;
        QColor rock = layer < 2 ? mix(t.glow, t.rock, 0.45 + layer * .26)
                                : mix(t.rock, t.pine, (layer - 2) * .40 + .16);
        p.setBrush(rock);
        QPolygonF ridge;
        ridge << QPointF(-5, 208);
        for (int x = -5; x <= 410; x += 5) {
            const double y = 83 + layer * 20 + (11 + layer) * std::sin(.022 * x + phase) +
                             6 * std::cos(.063 * x + layer) + std::sin(x * .099 + phase) * 4 +
                             noise() * 6 - qAbs(x - 235) * .07;
            ridge << QPointF(x, y);
            if (layer >= 2 && t.trees) {
                const double h = (1 + noise() * 4) * (layer - 1) * (layer == 4 ? 2 : 1);
                p.drawPolygon(QPolygonF{{x - h * .23, y + 6}, {x + 0., y - h}, {x + h * .23, y + 6}});
            }
        }
        ridge << QPointF(410, 210);
        p.drawPolygon(ridge);
    }
    p.setBrush(t.pine);
    if (t.trees) {
        for (int i = 0; i < 28; ++i) {
            double x = noise() * 411 - 5, h = 16 + noise() * 47;
            if (x > 100 && x < 305)
                h *= .43;
            for (int j = 0; j < 5; ++j) {
                double y = 207 - h + j * h * .14, w = h * (.09 + j * .027);
                p.drawPolygon(QPolygonF{{x, y}, {x - w, y + h * .41}, {x + w, y + h * .41}});
            }
        }
    } else {
        for (int i = 0; i < 58; ++i) {
            double x = noise() * 440 - 20, h = noise() * 32 + 9;
            p.drawRect(QRectF(x, 204 - h, noise() * 33 + 8, h));
        }
    }
    if (!tiny) {
        p.save();
        p.translate(333, 38);
        p.rotate(9);
        p.scale(.94, .94);
        parachute(p, t.sky, t.pine);
        p.restore();
        p.setPen(QPen(t.pine, 1.2, Qt::SolidLine, Qt::RoundCap));
        for (int i = 0; i < 6; ++i) {
            const double x = 173 + noise() * 60, y = 30 + noise() * 34, w = 1 + noise() * 3;
            p.drawPolyline(QPolygonF{{x - w, y - 1}, {x, y + 1}, {x + w, y - 1}});
        }
    }
}
} // namespace

QIcon icon(Symbol glyph, const QColor &ink, int size)
{
    QPixmap image(size * 3, size * 3);
    image.fill(Qt::transparent);
    QPainter p(&image);
    p.scale(size * 3 / 24., size * 3 / 24.);
    drawGlyph(p, glyph, ink);
    p.end();
    image.setDevicePixelRatio(3);
    return QIcon(image);
}

QPixmap mark(int size)
{
    QPixmap pix(size, size);
    pix.fill(Qt::transparent);
    QPainter p(&pix);
    p.setRenderHint(QPainter::Antialiasing);
    p.scale(size / 32., size / 32.);
    parachute(p, "#141a21", "#ffbc4b");
    return pix;
}

void landscape(QPainter &p, QRect rect, const QString &map, int radius)
{
    const bool tiny = rect.width() < 128;
    const auto key = "dl_scene_" + map + (tiny ? "_small" : "_big");
    QPixmap pix;
    if (!QPixmapCache::find(key, &pix)) {
        const int scale = tiny ? 1 : 3;
        pix = QPixmap(400 * scale, 200 * scale);
        QPainter g(&pix);
        g.setRenderHint(QPainter::Antialiasing);
        g.scale(scale, scale);
        paintScene(g, map, tiny);
        g.end();
        QPixmapCache::insert(key, pix);
    }
    p.save();
    p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    QPainterPath clip;
    clip.addRoundedRect(rect, radius, radius);
    p.setClipPath(clip, Qt::IntersectClip);
    const double ratio = double(rect.width()) / rect.height();
    QRectF src(pix.rect());
    if (ratio < 2) {
        double w = src.height() * ratio;
        src = QRectF((src.width() - w) * .52, 0, w, src.height());
    } else {
        double h = src.width() / ratio;
        src = QRectF(0, (src.height() - h) * .42, src.width(), h);
    }
    p.drawPixmap(QRectF(rect), pix, src);
    p.restore();
}
} // namespace dl::art
