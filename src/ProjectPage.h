#pragma once

#include <QWidget>
#include "FindingReport.h"

class ProjectRepository;
struct Project;
class VulnerabilityController;
class QNetworkAccessManager;
class ComponentRepository;
class ProjectComponentsModel;
class DependencyPage;
class VulnerabilityPage;
class QStackedWidget;
class QSplitter;
class QBoxLayout;
class QLineEdit;
class QResizeEvent;
class AppLogger;
class QLabel;
class QListWidget;
class QPushButton;
class QTextBrowser;

// Owns its widgets/dialogs; borrowed repository and logger must outlive the page.
class ProjectPage final : public QWidget
{
    Q_OBJECT

public:
    explicit ProjectPage(ProjectRepository& repository, ComponentRepository& components, AppLogger& logger, const QString& cacheDirectory, QWidget* parent = nullptr, QNetworkAccessManager* transport = nullptr);
    QString currentProjectId() const;
    ReportCaptureResult captureFindingReport(qsizetype candidateIndex) const;
    bool reportExporting() const { return m_reportExporting; }
    QString currentWorkspace() const;
    bool showWorkspace(const QString& routeId);

signals:
    void currentProjectChanged(const QString& projectId);
    void currentProjectStateChanged(const QString& projectId);
    void reportExportFinished(const ReportWriteResult& result);
    void workspaceChanged(const QString& routeId);

protected:
    void resizeEvent(QResizeEvent* event) override;

private:
    void setAnalysisVisible(bool visible);
    void updateWorkspaceLayout();
    QString selectedId() const;
    void reload(const QString& preferredId = {});
    void showSelection();
    void showCreateDialog();
    void confirmRemoval();
    void showSbomImport();
    ReportError reportInput(qsizetype candidateIndex, Project& project, std::optional<RiskEvidenceRequest>& request) const;
    void updateReportAvailability();
    void exportFindingReport(qsizetype candidateIndex);
    // Notification bookkeeping only; selection is always read from m_list.
    QString m_lastNotifiedProjectId;

    ProjectRepository& m_repository;
    ComponentRepository& m_components;
    AppLogger& m_logger;
    QListWidget* m_list;
    QLabel* m_empty;
    QLabel* m_error;
    QLabel* m_selectionHint;
    QTextBrowser* m_details;
    QPushButton* m_remove;
    QPushButton* m_import;
    QStackedWidget* m_workspaces;
    QWidget *m_managementWorkspace, *m_componentsWorkspace, *m_dependenciesWorkspace, *m_vulnerabilityWorkspace;
    QWidget* m_componentData;
    QLabel *m_componentsHint, *m_dependenciesHint, *m_vulnerabilityHint;
    QLineEdit* m_projectContext;
    QPushButton* m_switchProject;
    QSplitter* m_managementSplit;
    QBoxLayout* m_contextLayout;
    ProjectComponentsModel* m_componentModel;
    QLabel* m_componentSummary;
    QLabel* m_componentState;
    DependencyPage* m_dependencies;
    VulnerabilityPage* m_vulnerabilities;
    VulnerabilityController* m_vulnerabilityController;
    bool m_reportFeedbackCurrent = false; // Single active export still belongs to the displayed assessment.
    bool m_reportExporting = false; // Idle / Exporting (including save dialog); no queue.
};
