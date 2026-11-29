#pragma once

#include "RiskPriority.h"
#include <QScrollArea>

class QBoxLayout;
class QLabel;
class PercentilePlot;

// Read-only projection of one published decision. The controller owns time and selection.
class RiskSummaryView final : public QScrollArea {
public:
    RiskSummaryView();
    void clearResult(const QString& message);
    void showResult(const RiskEvidenceProfile&, const RiskPriorityAssessment&);
    static bool matches(const RiskEvidenceKey& request, const RiskEvidenceProfile&, const RiskPriorityAssessment&);

protected:
    void resizeEvent(QResizeEvent*) override;

private:
    QLabel* m_empty;
    QWidget* m_result;
    QBoxLayout* m_conclusions;
    QLabel* m_priority;
    QLabel* m_support;
    QLabel* m_supportNote;
    QLabel* m_driver;
    QLabel* m_basis;
    QLabel* m_metrics;
    PercentilePlot* m_plot;
    QLabel* m_provenance;
    QLabel* m_gaps;
    QLabel* m_snapshot;
};
