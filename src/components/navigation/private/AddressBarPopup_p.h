#pragma once

#include "components/foundation/FluentElement.h"
#include <QPointer>
#include <QWidget>

namespace fluent::collections {
class ListView;
}

namespace fluent::navigation::detail {

// Single-use picker. The address bar owns the current request and validates it after close.
// zh_CN: 弹层只用一次，地址栏负责在关闭后校验当前导航请求。
class AddressBarPopup final : public QWidget, public FluentElement {
    Q_OBJECT

public:
    AddressBarPopup(const QStringList& items, QWidget* owner);
    void showAt(QWidget* source, const QRect& anchor);

signals:
    void dismissed();
    void rowChosen(int row);

protected:
    void paintEvent(QPaintEvent*) override;
    bool eventFilter(QObject* watched, QEvent* event) override;
    void hideEvent(QHideEvent* event) override;

private:
    void activateRow(int row);

    collections::ListView* m_list;
    int m_shadowSize;
    QPointer<QWidget> m_trigger;
};

} // namespace fluent::navigation::detail
