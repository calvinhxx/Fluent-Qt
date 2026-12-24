#ifndef FLUENTQT_COMPONENTS_COLLECTIONS_DATAGRIDEDITMODEL_H
#define FLUENTQT_COMPONENTS_COLLECTIONS_DATAGRIDEDITMODEL_H

#include "../../compatibility/LibraryExport.h"
#include "../../compatibility/QtFeatures.h"
#include <QIdentityProxyModel>
#include <memory>

namespace fluent::collections {

/**
 * @brief Optional cell edit buffer for DataGrid. Assign a borrowed source, then give the view this proxy.
 * Drafts cover cell values only. The application owns validation, structure changes and durable transactions.
 * zh_CN: DataGrid 可选单元格编辑缓冲。绑定借用的源模型后将代理交给视图。仅缓存单元格的值，
 * 业务校验、结构修改和持久化事务由应用负责。
 */
class FLUENT_QT_EXPORT DataGridEditModel final : public QIdentityProxyModel {
    Q_OBJECT
    Q_PROPERTY(int pendingCount READ pendingCount NOTIFY pendingCountChanged)

public:
    explicit DataGridEditModel(QObject* parent = nullptr);
    ~DataGridEditModel() override;

    /** @brief Replacing, resetting or destroying the source clears its drafts.
     * zh_CN: 更换、重置或销毁源模型时清空其草稿。 */
    void setSourceModel(QAbstractItemModel* source) override;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    QMap<int, QVariant> itemData(const QModelIndex& index) const override;
    /** @brief Stages an editable value for both EditRole and DisplayRole. Other writes are rejected.
     * zh_CN: 暂存可编辑单元格的值，同时供编辑和显示角色读取。拒绝其他角色的写入。 */
    bool setData(const QModelIndex& index, const QVariant& value, int role = Qt::EditRole) override;
    bool setItemData(const QModelIndex& index, const QMap<int, QVariant>& roles) override;
    /** @brief Rejects clearing all roles, which would bypass drafts and erase source metadata.
     * zh_CN: 拒绝清空全部角色，防止绕过草稿并删除源模型的元数据。 */
    bool clearItemData(const QModelIndex&) FLUENT_QT6_ONLY_OVERRIDE { return false; }

    int pendingCount() const;
    /** @brief Returns the modified proxy indexes, including cells hidden by a filter above this proxy.
     * zh_CN: 返回本代理中已修改的索引，包含被上层筛选代理隐藏的单元格。 */
    QModelIndexList pendingIndexes() const;
    bool isModified(const QModelIndex& index) const;
    /** @brief Returns the source edit value captured at first edit, or the current value for unmodified cells.
     * zh_CN: 返回首次修改时的源编辑值，未修改的单元格返回当前源值。 */
    QVariant originalValue(const QModelIndex& index) const;
    /** @brief Reports whether the source value has changed since the first edit.
     * zh_CN: 源值在首次编辑后是否发生变化。 */
    bool hasConflict(const QModelIndex& index) const;

public slots:
    /** @brief Checks for conflicts before writing. Stops on rejection, retaining unwritten drafts.
     * Earlier accepted writes are not rolled back. No storage transaction is implied.
     * zh_CN: 写入前检查冲突。遇到拒绝立即停止，保留尚未写入的草稿。已接受的写入不回滚，不提供存储事务。 */
    bool applyChanges();
    /** @brief Discards all drafts without writing to the source.
     * zh_CN: 放弃全部草稿，不写入源模型。 */
    void discardChanges();
    /** @brief View-initiated submit/revert calls leave drafts and source transactions untouched.
     * zh_CN: 视图自动调用的 submit 和 revert 不影响草稿或源模型事务。 */
    bool submit() override { return true; }
    void revert() override {}

signals:
    void pendingCountChanged(int count);
    void pendingChangesChanged();

private:
    struct Private;
    std::unique_ptr<Private> d;
    QModelIndex sourceCell(const QModelIndex& index) const;
    void pruneDrafts();
    void invalidateDrafts();
    void notifyChanges();
};

} // namespace fluent::collections

#endif // FLUENTQT_COMPONENTS_COLLECTIONS_DATAGRIDEDITMODEL_H
