#include <QtCore/QBuffer>
#include <QtCore/QCoreApplication>
#include <QtCore/QDataStream>
#include <QtCore/QDir>
#include <QtCore/QFileInfo>
#include <QtCore/QSaveFile>
#include <QtCore/QTextStream>
#include <QtCore/QXmlStreamReader>
#include <QtGui/QImage>
#include <QtGui/QPainter>
#include <QtSvg/QSvgRenderer>

#include <algorithm>
#include <array>
#include <utility>

using namespace Qt::StringLiterals;

namespace {
// Renders the whole SVG, or only `element` scaled into `target`.
QByteArray render(QSvgRenderer &svg, int size, const QString &element = {}, QRectF target = {})
{
    QImage image(size, size, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    QPainter painter(&image);
    if (element.isEmpty())
        svg.render(&painter);
    else
        svg.render(&painter, element, target);
    painter.end();
    QByteArray png;
    QBuffer buffer(&png);
    if (!buffer.open(QIODevice::WriteOnly) || !image.save(&buffer, "PNG"))
        return {};
    return png;
}

bool writeIco(QSvgRenderer &svg, const QString &path)
{
    constexpr std::array sizes{ 16, 32, 48, 64, 128, 256 };
    std::array<QByteArray, sizes.size()> images;
    for (size_t i = 0; i < sizes.size(); ++i) {
        images[i] = render(svg, sizes[i]);
        if (images[i].isEmpty())
            return false;
    }

    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly))
        return false;
    QDataStream out(&file);
    out.setByteOrder(QDataStream::LittleEndian);
    out << quint16(0) << quint16(1) << quint16(sizes.size());
    auto offset = quint32(6 + 16 * sizes.size());
    for (size_t i = 0; i < sizes.size(); ++i) {
        const auto dimension = quint8(sizes[i] == 256 ? 0 : sizes[i]);
        const auto length = quint32(images[i].size());
        out << dimension << dimension << quint8(0) << quint8(0) << quint16(1) << quint16(32)
            << length << offset;
        offset += length;
    }
    for (const QByteArray &image : images)
        out.writeRawData(image.constData(), image.size());
    return out.status() == QDataStream::Ok && file.commit();
}

bool save(const QString &path, const QByteArray &content)
{
    if (content.isEmpty() || !QDir().mkpath(QFileInfo(path).absolutePath()))
        return false;
    QSaveFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(content) == content.size()
        && file.commit();
}

bool writeIconset(QSvgRenderer &svg, const QString &path)
{
    const QDir directory(path);
    for (const int size : { 16, 32, 128, 256, 512 }) {
        for (const int scale : { 1, 2 }) {
            const QString name = u"icon_%1x%1%2.png"_s.arg(size).arg(scale == 2 ? u"@2x"_s : u""_s);
            if (!save(directory.filePath(name), render(svg, size * scale)))
                return false;
        }
    }
    return true;
}

QString fillOf(const QString &svgPath, QStringView id)
{
    QFile file(svgPath);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    QXmlStreamReader xml(&file);
    while (!xml.atEnd())
        if (xml.readNext() == QXmlStreamReader::StartElement
            && xml.attributes().value("id"_L1) == id)
            return xml.attributes().value("fill"_L1).toString();
    return {};
}

// Launchers mask an Android icon to their own shape, so it comes in layers: the fill of the
// SVG's "background" element as the background, and its "artwork" element as the foreground.
// The foreground canvas is 108 dp, of which a launcher shows the middle 72 dp and may cut into
// that, so the artwork stays within the middle 54 dp.
bool writeAndroidResources(QSvgRenderer &svg, const QString &svgPath, const QString &path)
{
    const QString background = fillOf(svgPath, u"background");
    if (background.isEmpty() || !svg.elementExists(u"artwork"_s))
        return false;
    const QDir res(path);
    const QRectF artwork = svg.boundsOnElement(u"artwork"_s);
    constexpr std::array densities{
        std::pair{ "mdpi",    1.0 },
        std::pair{ "hdpi",    1.5 },
        std::pair{ "xhdpi",   2.0 },
        std::pair{ "xxhdpi",  3.0 },
        std::pair{ "xxxhdpi", 4.0 }
    };
    for (const auto &[density, scale] : densities) {
        const int size = qRound(108 * scale);
        const double fit = 54 * scale / std::max(artwork.width(), artwork.height());
        QRectF target(0, 0, artwork.width() * fit, artwork.height() * fit);
        target.moveCenter(QPointF(size / 2.0, size / 2.0));
        const auto name = u"mipmap-%1/ic_launcher_foreground.png"_s.arg(QLatin1StringView(density));
        if (!save(res.filePath(name), render(svg, size, u"artwork"_s, target)))
            return false;
    }
    // Android 13 tints the monochrome layer for themed icons; it reads only the alpha channel.
    const QByteArray icon = R"(<?xml version="1.0" encoding="utf-8"?>
<adaptive-icon xmlns:android="http://schemas.android.com/apk/res/android">
    <background android:drawable="@color/ic_launcher_background"/>
    <foreground android:drawable="@mipmap/ic_launcher_foreground"/>
    <monochrome android:drawable="@mipmap/ic_launcher_foreground"/>
</adaptive-icon>
)";
    const QByteArray color = uR"(<?xml version="1.0" encoding="utf-8"?>
<resources>
    <color name="ic_launcher_background">%1</color>
</resources>
)"_s.arg(background)
                                 .toUtf8();
    return save(res.filePath(u"mipmap-anydpi/ic_launcher.xml"_s), icon)
        && save(res.filePath(u"values/ic_launcher_background.xml"_s), color);
}
} // namespace

int main(int argc, char *argv[])
{
    const QCoreApplication app(argc, argv);
    const QStringList arguments = QCoreApplication::arguments();
    if (arguments.size() != 3) {
        QTextStream(stderr)
            << "Usage: app_icon_generator input.svg output.ico|output.iconset|android/res\n";
        return 1;
    }

    QSvgRenderer svg(arguments[1]);
    const QString &output = arguments[2];
    const QFileInfo outputInfo(output);
    const QString extension = outputInfo.suffix();
    const bool ok = svg.isValid()
        && (extension == u"ico"_s ? writeIco(svg, output)
                : extension == u"iconset"_s
                ? writeIconset(svg, output)
                : outputInfo.fileName() == u"res"_s
                    && writeAndroidResources(svg, arguments[1], output));
    if (!ok)
        QTextStream(stderr)
            << "Failed to generate icon from " << arguments[1] << " to " << output << '\n';
    return ok ? 0 : 1;
}
