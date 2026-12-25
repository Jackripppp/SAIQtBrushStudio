#include "PsdDocumentIO.h"

#include <algorithm>
#include <cstdint>
#include <vector>
#include <string>
#include <type_traits>
#include <QPainter>
#include <QFile>
#include <QByteArray>

#include "Psd.h"
#include "PsdMallocAllocator.h"
#include "PsdNativeFile.h"
#include "PsdDocument.h"
#include "PsdColorMode.h"
#include "PsdLayer.h"
#include "PsdChannel.h"
#include "PsdChannelType.h"
#include "PsdLayerType.h"
#include "PsdLayerMaskSection.h"
#include "PsdParseDocument.h"
#include "PsdParseLayerMaskSection.h"
#include "PsdExport.h"
#include "PsdExportDocument.h"
#include "PsdCompressionType.h"

namespace {
int findChannel(const psd::Layer& layer, int16_t type)
{
    for (unsigned int i = 0; i < layer.channelCount; ++i) {
        if (layer.channels[i].type == type && layer.channels[i].data)
            return static_cast<int>(i);
    }
    return -1;
}

template<typename T>
float channelValue(const void* data, int index)
{
    const T value = static_cast<const T*>(data)[index];
    if constexpr (std::is_same<T, uint8_t>::value)
        return float(value) / 255.0f;
    else if constexpr (std::is_same<T, uint16_t>::value)
        return float(value) / 65535.0f;
    else
        return std::max(0.0f, std::min(1.0f, value));
}

template<typename T>
void copyLayerPixels(QImage& image, const psd::Layer& layer,
                     const void* red, const void* green, const void* blue,
                     const void* alpha)
{
    const int layerWidth = layer.right - layer.left;
    const int layerHeight = layer.bottom - layer.top;
    if (layerWidth <= 0 || layerHeight <= 0) return;

    const int x0 = std::max(0, int(layer.left));
    const int y0 = std::max(0, int(layer.top));
    const int x1 = std::min(image.width(), int(layer.right));
    const int y1 = std::min(image.height(), int(layer.bottom));
    for (int y = y0; y < y1; ++y) {
        QRgb* row = reinterpret_cast<QRgb*>(image.scanLine(y));
        const int sourceY = y - int(layer.top);
        for (int x = x0; x < x1; ++x) {
            const int sourceIndex = sourceY * layerWidth + (x - int(layer.left));
            const int r = qRound(channelValue<T>(red, sourceIndex) * 255.0f);
            const int g = qRound(channelValue<T>(green, sourceIndex) * 255.0f);
            const int b = qRound(channelValue<T>(blue, sourceIndex) * 255.0f);
            const int a = alpha ? qRound(channelValue<T>(alpha, sourceIndex) * 255.0f) : 255;
            row[x] = qRgba(r, g, b, a);
        }
    }
}


uint32_t readBE32(const QByteArray& bytes, qsizetype offset)
{
    return (uint32_t(uint8_t(bytes[offset])) << 24) |
           (uint32_t(uint8_t(bytes[offset + 1])) << 16) |
           (uint32_t(uint8_t(bytes[offset + 2])) << 8) |
           uint32_t(uint8_t(bytes[offset + 3]));
}

uint16_t readBE16(const QByteArray& bytes, qsizetype offset)
{
    return uint16_t((uint16_t(uint8_t(bytes[offset])) << 8) |
                    uint16_t(uint8_t(bytes[offset + 1])));
}

void writeBE32(QByteArray& bytes, qsizetype offset, uint32_t value)
{
    bytes[offset] = char((value >> 24) & 0xff);
    bytes[offset + 1] = char((value >> 16) & 0xff);
    bytes[offset + 2] = char((value >> 8) & 0xff);
    bytes[offset + 3] = char(value & 0xff);
}

uint32_t blendKey(const QString& mode)
{
    const char* key = "norm";
    if (mode == "Multiply") key = "mul ";
    else if (mode == "Screen") key = "scrn";
    else if (mode == "Overlay") key = "over";
    else if (mode == "Darken") key = "dark";
    else if (mode == "Lighten") key = "lite";
    else if (mode == "Difference") key = "diff";
    else if (mode == "Addition") key = "lddg";
    return (uint32_t(uint8_t(key[0])) << 24) | (uint32_t(uint8_t(key[1])) << 16) |
           (uint32_t(uint8_t(key[2])) << 8) | uint32_t(uint8_t(key[3]));
}

QString blendModeFromKey(uint32_t key)
{
    if (key == blendKey("Multiply")) return "Multiply";
    if (key == blendKey("Screen")) return "Screen";
    if (key == blendKey("Overlay")) return "Overlay";
    if (key == blendKey("Darken")) return "Darken";
    if (key == blendKey("Lighten")) return "Lighten";
    if (key == blendKey("Difference")) return "Difference";
    if (key == blendKey("Addition")) return "Addition";
    return "Normal";
}

// The pinned PSD SDK exporter currently hardcodes norm/100%/visible for
// every layer. Patch those standard PSD layer-record fields after export.
bool patchLayerMetadata(const QString& path, const QVector<PsdLayerData>& layers, QString& error)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadWrite)) {
        error = "Could not reopen the exported PSD to write layer blend metadata.";
        return false;
    }
    QByteArray bytes = file.readAll();
    const qsizetype size = bytes.size();
    if (size < 34 || bytes.left(4) != "8BPS") {
        error = "The PSD writer produced an invalid file header.";
        return false;
    }

    qsizetype offset = 26;
    if (offset + 4 > size) return false;
    const uint32_t colorLength = readBE32(bytes, offset); offset += 4 + colorLength;
    if (offset + 4 > size) return false;
    const uint32_t resourcesLength = readBE32(bytes, offset); offset += 4 + resourcesLength;
    if (offset + 4 > size) return false;
    const uint32_t layerMaskLength = readBE32(bytes, offset); offset += 4;
    const qsizetype layerMaskEnd = offset + layerMaskLength;
    if (layerMaskEnd > size || offset + 6 > layerMaskEnd) {
        error = "The exported PSD layer section is malformed.";
        return false;
    }

    const uint32_t layerInfoLength = readBE32(bytes, offset); offset += 4;
    const qsizetype layerInfoEnd = offset + layerInfoLength;
    if (layerInfoEnd > layerMaskEnd || offset + 2 > layerInfoEnd) {
        error = "The exported PSD layer records are incomplete.";
        return false;
    }
    const int layerCount = int(readBE16(bytes, offset)); offset += 2;
    if (layerCount != layers.size()) {
        error = "The exported PSD layer count did not match the document.";
        return false;
    }

    for (int record = 0; record < layerCount; ++record) {
        if (offset + 18 > layerInfoEnd) {
            error = "A PSD layer record was truncated.";
            return false;
        }
        offset += 16; // bounds
        const uint16_t channelCount = readBE16(bytes, offset); offset += 2;
        const qsizetype channelInfoBytes = qsizetype(channelCount) * 6;
        if (offset + channelInfoBytes + 16 > layerInfoEnd) {
            error = "A PSD layer channel table was invalid.";
            return false;
        }
        offset += channelInfoBytes;
        if (bytes.mid(offset, 4) != "8BIM") {
            error = "A PSD layer blend signature was invalid.";
            return false;
        }
        offset += 4;
        const int sourceIndex = layers.size() - 1 - record;
        const PsdLayerData& layer = layers[sourceIndex];
        writeBE32(bytes, offset, blendKey(layer.blendMode)); offset += 4;
        bytes[offset++] = char(qBound(0, layer.opacity, 100) * 255 / 100);
        offset += 1; // clipping
        const qsizetype flagsOffset = offset;
        uint8_t flags = uint8_t(bytes[flagsOffset]);
        if (layer.visible) flags &= uint8_t(~0x02);
        else flags |= 0x02;
        bytes[flagsOffset] = char(flags);
        offset += 2; // flags and filler
        if (offset + 4 > layerInfoEnd) {
            error = "A PSD layer extra-data length was missing.";
            return false;
        }
        const uint32_t extraLength = readBE32(bytes, offset);
        offset += 4 + extraLength;
        if (offset > layerInfoEnd) {
            error = "A PSD layer extra-data block exceeded its section.";
            return false;
        }
    }

    if (!file.seek(0) || file.write(bytes) != bytes.size() || !file.resize(bytes.size())) {
        error = "Could not write PSD layer blend metadata.";
        return false;
    }
    return true;
}

QByteArray safeLayerName(const QString& name)
{
    QByteArray bytes = name.toLatin1();
    if (bytes.isEmpty()) bytes = "Layer";
    if (bytes.size() > 240) bytes.truncate(240);
    return bytes;
}
}

bool PsdDocumentIO::load(const QString& path, QSize& canvasSize,
                         QVector<PsdLayerData>& layers, QString& error)
{
    psd::MallocAllocator allocator;
    psd::NativeFile file(&allocator);
    const std::wstring nativePath = path.toStdWString();
    if (!file.OpenRead(nativePath.c_str())) {
        error = "Could not open the PSD file.";
        return false;
    }

    psd::Document* document = psd::CreateDocument(&file, &allocator);
    if (!document) {
        file.Close();
        error = "The PSD file could not be parsed.";
        return false;
    }

    if (document->colorMode != psd::colorMode::RGB ||
        (document->bitsPerChannel != 8 && document->bitsPerChannel != 16 &&
         document->bitsPerChannel != 32) ||
        document->width == 0 || document->height == 0 ||
        document->width > 30000 || document->height > 30000) {
        psd::DestroyDocument(document, &allocator);
        file.Close();
        error = "This first PSD importer supports RGB documents with 8-, 16-, or 32-bit channels.";
        return false;
    }

    psd::LayerMaskSection* section = psd::ParseLayerMaskSection(document, &file, &allocator);
    if (!section) {
        psd::DestroyDocument(document, &allocator);
        file.Close();
        error = "The PSD layer data could not be read.";
        return false;
    }

    QVector<PsdLayerData> imported;
    for (int i = int(section->layerCount) - 1; i >= 0; --i) {
        psd::Layer* layer = &section->layers[i];
        if (layer->type != psd::layerType::ANY) continue;

        const int width = layer->right - layer->left;
        const int height = layer->bottom - layer->top;
        if (width <= 0 || height <= 0 || width > 30000 || height > 30000) continue;

        psd::ExtractLayer(document, &file, &allocator, layer);
        const int rIndex = findChannel(*layer, psd::channelType::R);
        const int gIndex = findChannel(*layer, psd::channelType::G);
        const int bIndex = findChannel(*layer, psd::channelType::B);
        const int aIndex = findChannel(*layer, psd::channelType::TRANSPARENCY_MASK);
        if (rIndex < 0 || gIndex < 0 || bIndex < 0) continue;

        const void* red = layer->channels[rIndex].data;
        const void* green = layer->channels[gIndex].data;
        const void* blue = layer->channels[bIndex].data;
        const void* alpha = aIndex >= 0 ? layer->channels[aIndex].data : nullptr;

        QImage image(QSize(int(document->width), int(document->height)), QImage::Format_ARGB32);
        image.fill(Qt::transparent);
        if (document->bitsPerChannel == 8)
            copyLayerPixels<uint8_t>(image, *layer, red, green, blue, alpha);
        else if (document->bitsPerChannel == 16)
            copyLayerPixels<uint16_t>(image, *layer, red, green, blue, alpha);
        else
            copyLayerPixels<float>(image, *layer, red, green, blue, alpha);

        QString name;
        if (layer->utf16Name)
            name = QString::fromUtf16(reinterpret_cast<const char16_t*>(layer->utf16Name));
        if (name.isEmpty() && layer->name.GetLength() > 0)
            name = QString::fromLatin1(layer->name.c_str());
        if (name.isEmpty()) name = QString("Layer %1").arg(imported.size() + 1);

        PsdLayerData data;
        data.name = name;
        data.image = image;
        data.visible = layer->isVisible;
        data.opacity = qBound(0, qRound(float(layer->opacity) * 100.0f / 255.0f), 100);
        data.blendMode = blendModeFromKey(layer->blendModeKey);
        imported.push_back(data);
    }

    psd::DestroyLayerMaskSection(section, &allocator);
    psd::DestroyDocument(document, &allocator);
    file.Close();

    if (imported.isEmpty()) {
        error = "No supported RGB pixel layers were found in this PSD.";
        return false;
    }

    // Layer images are expanded to the full PSD canvas during decoding.
    canvasSize = imported.first().image.size();
    layers = imported;
    return true;
}

bool PsdDocumentIO::save(const QString& path, const QSize& canvasSize,
                         const QVector<PsdLayerData>& layers,
                         const QImage& mergedImage, QString& error)
{
    if (canvasSize.isEmpty() || layers.isEmpty() || layers.size() > 128) {
        error = "PSD export requires between 1 and 128 layers and a valid canvas size.";
        return false;
    }

    psd::MallocAllocator allocator;
    const std::wstring nativePath = path.toStdWString();
    psd::NativeFile file(&allocator);
    if (!file.OpenWrite(nativePath.c_str())) {
        error = "Could not create the PSD file.";
        return false;
    }

    psd::ExportDocument* document = psd::CreateExportDocument(
        &allocator, unsigned(canvasSize.width()), unsigned(canvasSize.height()),
        8u, psd::exportColorMode::RGB);
    if (!document) {
        file.Close();
        error = "Could not create the PSD document.";
        return false;
    }

    const int pixelCount = canvasSize.width() * canvasSize.height();
    std::vector<uint8_t> red(pixelCount), green(pixelCount), blue(pixelCount);
    std::vector<uint8_t> alpha(pixelCount);

    // PSD layer records are stored top-to-bottom; the editor stack is bottom-to-top.
    for (int i = layers.size() - 1; i >= 0; --i) {
        const PsdLayerData& layer = layers[i];
        const QByteArray name = safeLayerName(layer.name);
        const unsigned int index = psd::AddLayer(document, &allocator, name.constData());
        QImage image = layer.image.convertToFormat(QImage::Format_ARGB32);
        if (image.size() != canvasSize) {
            QImage normalized(canvasSize, QImage::Format_ARGB32);
            normalized.fill(Qt::transparent);
            {
                QPainter painter(&normalized);
                painter.drawImage(0, 0, image);
            }
            image = normalized;
        }

        for (int y = 0; y < canvasSize.height(); ++y) {
            const QRgb* row = reinterpret_cast<const QRgb*>(image.constScanLine(y));
            for (int x = 0; x < canvasSize.width(); ++x) {
                const int p = y * canvasSize.width() + x;
                const QRgb pixel = row[x];
                red[p] = uint8_t(qRed(pixel));
                green[p] = uint8_t(qGreen(pixel));
                blue[p] = uint8_t(qBlue(pixel));
                alpha[p] = uint8_t(qAlpha(pixel));
            }
        }
        psd::UpdateLayer(document, &allocator, index, psd::exportChannel::RED, 0, 0,
                         canvasSize.width(), canvasSize.height(), red.data(), psd::compressionType::ZIP);
        psd::UpdateLayer(document, &allocator, index, psd::exportChannel::GREEN, 0, 0,
                         canvasSize.width(), canvasSize.height(), green.data(), psd::compressionType::ZIP);
        psd::UpdateLayer(document, &allocator, index, psd::exportChannel::BLUE, 0, 0,
                         canvasSize.width(), canvasSize.height(), blue.data(), psd::compressionType::ZIP);
        psd::UpdateLayer(document, &allocator, index, psd::exportChannel::ALPHA, 0, 0,
                         canvasSize.width(), canvasSize.height(), alpha.data(), psd::compressionType::ZIP);
    }

    QImage merged = mergedImage.convertToFormat(QImage::Format_ARGB32);
    if (merged.size() != canvasSize) {
        QImage normalized(canvasSize, QImage::Format_ARGB32);
        normalized.fill(Qt::transparent);
        {
            QPainter painter(&normalized);
            painter.drawImage(0, 0, merged);
        }
        merged = normalized;
    }
    for (int y = 0; y < canvasSize.height(); ++y) {
        const QRgb* row = reinterpret_cast<const QRgb*>(merged.constScanLine(y));
        for (int x = 0; x < canvasSize.width(); ++x) {
            const int p = y * canvasSize.width() + x;
            red[p] = uint8_t(qRed(row[x]));
            green[p] = uint8_t(qGreen(row[x]));
            blue[p] = uint8_t(qBlue(row[x]));
        }
    }
    psd::UpdateMergedImage(document, &allocator, red.data(), green.data(), blue.data());
    psd::WriteDocument(document, &allocator, &file);
    const bool wroteData = file.GetSize() > 0;
    psd::DestroyExportDocument(document, &allocator);
    file.Close();

    if (!wroteData) {
        error = "The PSD writer did not produce an output file.";
        return false;
    }
    return patchLayerMetadata(path, layers, error);
}
