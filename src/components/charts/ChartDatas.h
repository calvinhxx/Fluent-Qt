#pragma once

#include "ChartTypes.h"
#include <QUuid>
#include <QVariant>
#include <memory>
#include <utility>
#include <variant>

namespace fluent::charts {

using ChartRevision = quint64;
enum class ChartDimensionType { Number, Integer, Boolean, Text, Category, Time };
enum class ChartOrdering { SourceOrder, NondecreasingX };

struct ChartDimension {
    QString name;
    ChartDimensionType type = ChartDimensionType::Number;
    QString label;
    QString unit;
};

struct ChartRecord {
    QString id;
    QString name;
    QVariantList values;
    bool valid = true;
};

using ChartDimensionRef = std::variant<QString, int>;
using ChartChannel = QVector<ChartDimensionRef>;

struct ChartEncode {
    ChartChannel x;
    ChartChannel y;
    ChartChannel value;
    ChartChannel tooltip;
    ChartChannel label;
    ChartChannel color;
    ChartChannel size;
    ChartChannel radius;
    ChartChannel angle;
    ChartChannel radar;
    ChartChannel geo;
    ChartChannel parallel;
    ChartChannel calendar;
    ChartChannel singleAxis;
};

struct ChartSeriesMapping {
    ChartSeriesId seriesId = 0;
    ChartEncode encode;
    ChartOrdering ordering = ChartOrdering::SourceOrder;
};

struct ChartTable {
    QVector<ChartRecord> rows;
};

struct ChartTreeNode {
    ChartRecord record;
    QString parentId;
};

struct ChartHierarchy {
    QVector<ChartTreeNode> nodes;
};

struct ChartEdge {
    QString id;
    QString sourceId;
    QString targetId;
    std::optional<double> weight;
};

struct ChartGraph {
    QVector<ChartRecord> nodes;
    QVector<ChartEdge> edges;
};

struct ChartPath {
    QString id;
    QVector<ChartRecord> vertices;
};

using ChartTopology = std::variant<ChartTable, ChartHierarchy, ChartGraph, QVector<ChartPath>>;

/**
 * @brief One dataset with a shared schema and exactly one topology.
 * zh_CN: 具有统一维度定义和单一拓扑的数据集。
 */
struct ChartDataset {
    QVector<ChartDimension> dimensions;
    ChartTopology topology;
};

struct ChartVersion {
    QUuid sourceId;
    ChartRevision revision = 0;

    [[nodiscard]] bool operator==(const ChartVersion& other) const noexcept
    {
        return sourceId == other.sourceId && revision == other.revision;
    }
    [[nodiscard]] bool operator!=(const ChartVersion& other) const noexcept { return !(*this == other); }
};

class ChartSnapshot;
using ChartSnapshotPtr = std::shared_ptr<const ChartSnapshot>;

// Only publishers can issue a versioned snapshot. Edit a dataset copy, never a publication.
// zh_CN: 只有发布者能创建带版本的快照；编辑数据集副本，不修改发布内容。
class ChartSnapshot final {
public:
    const ChartVersion version;
    const ChartDataset data;

private:
    friend class ChartDatasetContract;
    ChartSnapshot(ChartVersion stamp, ChartDataset dataset) : version(std::move(stamp)), data(std::move(dataset)) {}
    ChartSnapshot(const ChartSnapshot&) = delete;
};

struct ChartReplace {
    ChartDataset data;
};

struct ChartAppend {
    QVector<ChartRecord> rows;
};

struct ChartRemoveBefore {
    int firstRow = 0;
};

struct ChartClear {};

struct ChartMutation {
    ChartVersion baseVersion;
    std::variant<ChartReplace, ChartAppend, ChartRemoveBefore, ChartClear> operation;
};

struct ChartPublicationResult {
    enum class Code {
        Ok = 0,
        StaleRevision,
        WrongThread,
        ReentrantWrite,
        InvalidDimension,
        InvalidRecord,
        DuplicateId,
        InvalidReference,
        InvalidTopology,
        InvalidRange,
        UnorderedX,
        UnknownSeries,
        BucketMismatch,
        WrongSource,
        MissingSnapshot,
        DuplicateSeries,
        BatchRejected
    };
    Code code = Code::Ok;
    QString path;
    QString message;
    ChartVersion version;
    [[nodiscard]] bool success() const noexcept { return code == Code::Ok; }
};

/**
 * @brief Abstract publication protocol, independent of the indexed XY model.
 * zh_CN: 独立于现有索引式 XY 模型的抽象发布协议。
 */
class ChartDatasetContract {
public:
    virtual ~ChartDatasetContract() = default;
    /** @brief Returns data and revision from the same publication.
     * zh_CN: 返回同一次发布的数据与版本。
     */
    [[nodiscard]] virtual ChartSnapshotPtr snapshot() const = 0;
    /** @brief Applies one revision-checked mutation on the model thread.
     * zh_CN: 在模型线程校验版本并原子应用一次变更。
     * @pre Caller and publisher must release writable references, pointers and iterators
     * into submitted storage before handoff. Edit a value copy after publication.
     * zh_CN: 交接前调用方和发布方须放弃指向提交数据的可写引用、指针及迭代器；发布后编辑值副本。
     */
    [[nodiscard]] virtual ChartPublicationResult publish(const ChartMutation& mutation) = 0;

protected:
    [[nodiscard]] static ChartSnapshotPtr makeSnapshot(ChartVersion version, ChartDataset data)
    {
        // Qt copies may share nested storage. Finish all in-place edits before sharing.
        // zh_CN: Qt 值副本可能共享嵌套存储；共享前须结束所有原地编辑。
        return ChartSnapshotPtr(new ChartSnapshot(std::move(version), std::move(data)));
    }
};

struct ChartSeriesCandidate {
    ChartSeriesMapping mapping;
    ChartSnapshotPtr snapshot;

    // Check against the binding's source and last accepted revision (zero before first acceptance).
    // zh_CN: 按绑定来源及上次接受的版本校验；首次接受前版本为零。
    [[nodiscard]] ChartPublicationResult::Code checkVersion(const ChartVersion& current) const noexcept
    {
        using Code = ChartPublicationResult::Code;
        if (!snapshot)
            return Code::MissingSnapshot;
        if (current.sourceId.isNull() || snapshot->version.sourceId != current.sourceId)
            return Code::WrongSource;
        return snapshot->version.revision < current.revision ? Code::StaleRevision : Code::Ok;
    }
};

struct ChartSeriesAcceptance {
    ChartSeriesId seriesId = 0;
    std::optional<ChartVersion> attemptedVersion;
    std::optional<ChartVersion> acceptedVersion;
    ChartPublicationResult::Code code = ChartPublicationResult::Code::Ok;
    QString path;
    QString message;
};

/**
 * @brief Accepts a single binding or a complete batch atomically.
 * zh_CN: 原子接受单个绑定或整个批次。
 */
class ChartSeriesContract {
public:
    virtual ~ChartSeriesContract() = default;
    [[nodiscard]] virtual ChartSeriesAcceptance accept(const ChartSeriesMapping& mapping,
        const ChartSnapshotPtr& snapshot) = 0;
    /** @brief Checks candidate buckets together and returns one result per input in order.
     * zh_CN: 联合校验候选分桶，按输入顺序逐项返回结果。
     */
    [[nodiscard]] virtual QVector<ChartSeriesAcceptance> acceptBatch(
        const QVector<ChartSeriesCandidate>& candidates) = 0;
    [[nodiscard]] virtual ChartSnapshotPtr acceptedSnapshot(ChartSeriesId seriesId) const = 0;
};

} // namespace fluent::charts
