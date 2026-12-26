#pragma once

#include <FluentQt/FluentQt.h>
#include <QMap>

namespace fluent::gallery {

// AddressBar switches between Breadcrumb and LineEdit. The sample owns the
// folder tree and confirms requests without accessing the file system.
// zh_CN: AddressBar 在 Breadcrumb 与 LineEdit 之间切换。示例管理文件夹树并确认导航，无需访问磁盘。
class AddressBarSample final : public layout::Field {
public:
    explicit AddressBarSample(QWidget* parent = nullptr) : Field(parent)
    {
        setLabelText(QStringLiteral("Location"));
        setMaximumWidth(620);
        m_bar = new navigation::AddressBar(this);
        m_bar->setObjectName(QStringLiteral("galleryAddressBar"));
        setEditor(m_bar, WidgetOwnership::Owned);
        connect(m_bar, &navigation::AddressBar::addressSubmitted, this, &AddressBarSample::navigate);
        connect(m_bar, &navigation::AddressBar::segmentActivated, this, [this](int i) { navigate(prefix(i)); });
        connect(m_bar, &navigation::AddressBar::childActivated, this, [this](int i, const QString& child) {
            navigate(prefix(i) + QLatin1Char('/') + child);
        });
        navigate(QStringLiteral("Workspace/Documents/Reports"));
    }

private:
    QString prefix(int i) const { return m_bar->segments().mid(0, i + 1).join(QLatin1Char('/')); }

    void navigate(const QString& path)
    {
        using State = layout::Field::ValidationState;
        if (!m_folders.contains(path)) {
            setValidationState(State::Error);
            setValidationMessage(QStringLiteral("Unknown folder. Try Workspace/Documents."));
            return;
        }
        setValidationState(State::None);
        setValidationMessage({});
        m_bar->setAddress(path);
        for (int i = 0; i < m_bar->segments().size(); ++i)
            m_bar->setChildItems(i, m_folders.value(prefix(i)));
        setHelperText(QStringLiteral("Current folder: %1").arg(path));
    }

    navigation::AddressBar* m_bar = nullptr;
    const QMap<QString, QStringList> m_folders{
        {"Workspace", {"Documents", "Pictures"}},
        {"Workspace/Documents",
            {"Reports", "Letters", "Designs", "Specs", "Contracts", "Invoices", "Presentations", "Templates",
                "Research", "Snapshots", "Meetings", "Budgets", "Roadmaps", "Releases", "Metrics", "Policies", "Assets",
                "Backups", "Annual-Financial-Compliance-Review-2026-Final-Archive"}},
        {"Workspace/Documents/Reports", {"2026"}},
        {"Workspace/Documents/Reports/2026", {"Quarterly"}},
        {"Workspace/Documents/Reports/2026/Quarterly", {"Q4"}},
        {"Workspace/Documents/Reports/2026/Quarterly/Q4", {"Regional"}},
        {"Workspace/Documents/Reports/2026/Quarterly/Q4/Regional", {"Archive"}},
        {"Workspace/Documents/Reports/2026/Quarterly/Q4/Regional/Archive", {}},
        {"Workspace/Documents/Letters", {}},
        {"Workspace/Documents/Designs", {}},
        {"Workspace/Documents/Specs", {}},
        {"Workspace/Documents/Contracts", {}},
        {"Workspace/Documents/Invoices", {}},
        {"Workspace/Documents/Presentations", {}},
        {"Workspace/Documents/Templates", {}},
        {"Workspace/Documents/Research", {}},
        {"Workspace/Documents/Snapshots", {}},
        {"Workspace/Documents/Meetings", {}},
        {"Workspace/Documents/Budgets", {}},
        {"Workspace/Documents/Roadmaps", {}},
        {"Workspace/Documents/Releases", {}},
        {"Workspace/Documents/Metrics", {}},
        {"Workspace/Documents/Policies", {}},
        {"Workspace/Documents/Assets", {}},
        {"Workspace/Documents/Backups", {}},
        {"Workspace/Documents/Annual-Financial-Compliance-Review-2026-Final-Archive", {}},
        {"Workspace/Pictures", {"Travel"}},
        {"Workspace/Pictures/Travel", {}},
    };
};

} // namespace fluent::gallery
