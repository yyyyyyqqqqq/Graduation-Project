#include "RiskSummaryView.h"
#include "PresentationText.h"
#include <QBoxLayout>
#include <QLabel>
#include <QLocale>
#include <QPainter>
#include <QResizeEvent>

namespace {
QLabel* label(const char* name, const QString& style = {})
{
    auto* result = new QLabel;
    result->setObjectName(name);
    result->setTextFormat(Qt::PlainText);
    result->setWordWrap(true);
    result->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    result->setTextInteractionFlags(Qt::TextSelectableByMouse);
    result->setStyleSheet(style);
    return result;
}

QString decimal(double value)
{
    return QLocale::c().toString(value, 'g', QLocale::FloatingPointShortest);
}

QString utc(const QDateTime& value)
{
    return value.toUTC().toString(Qt::ISODateWithMs);
}

QString evidenceNotes(const RiskEvidenceProfile& p, const RiskPriorityAssessment& a)
{
    // Group repeated conditions for the overview. Full readers retain every CVE and provider row.
    QStringList notes;
    QSet<QString> seen;
    auto add = [&](const QString& cve, const QString& condition) {
        if (!seen.contains(condition)) {
            seen.insert(condition);
            notes << (cve.isEmpty() ? condition : cve + " · " + condition);
        }
    };
    for (const auto& row : p.epss) {
        if (row.status != EpssStatus::Available)
            add(row.cve, PresentationText::epssStatusLabel(row.status));
        if (row.error != QueryError::None) add(row.cve, "EPSS · " + queryErrorCode(row.error));
        if (row.cacheError != QueryError::None) add(row.cve, "EPSS 缓存 · " + queryErrorCode(row.cacheError));
    }
    for (const auto& row : p.kev) {
        if (row.status == KevStatus::Unknown || row.status == KevStatus::NotQueryable)
            add(row.cve, PresentationText::kevStatusLabel(row.status));
        if (row.error != QueryError::None) add(row.cve, "KEV · " + queryErrorCode(row.error));
        if (row.cacheError != QueryError::None) add(row.cve, "KEV 缓存 · " + queryErrorCode(row.cacheError));
    }
    for (const auto& row : a.evidenceFreshness) {
        auto noteTime = [&](const QString& provider, EffectiveDecisionFreshness value) {
            if (value == EffectiveDecisionFreshness::Stale || value == EffectiveDecisionFreshness::Ineligible)
                add(row.cve, provider + " · " + PresentationText::effectiveFreshnessLabel(value));
        };
        noteTime("EPSS", row.epss);
        noteTime("KEV", row.kev);
    }
    return notes.isEmpty() ? QString() : QStringLiteral("证据限制（每类列一例，逐 CVE 明细见结果解释）\n") + notes.join('\n');
}
}

// The labels occupy separate rows outside the plot, including at equality and both endpoints.
class PercentilePlot final : public QWidget {
public:
    PercentilePlot() {
        setObjectName("riskPercentilePlot");
        setAccessibleName(QStringLiteral("EPSS 百分位与研究阈值，轴范围 0 至 1"));
        setFixedHeight(46);
        setMaximumWidth(660);
    }
    void setValues(double percentile, double threshold) {
        m_percentile = percentile;
        m_threshold = threshold;
        setAccessibleDescription(QStringLiteral("实心圆 %1，虚线阈值 %2").arg(decimal(percentile), decimal(threshold)));
        update();
    }
protected:
    void paintEvent(QPaintEvent*) override {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        const QRectF track(8, 12, qMax(1, width()-16), 6);
        const qreal marker = track.left() + track.width()*m_percentile;
        const qreal threshold = track.left() + track.width()*m_threshold;
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor("#dbe6ec"));
        painter.drawRoundedRect(track, 3, 3);
        painter.setBrush(QColor("#287b87"));
        painter.drawRoundedRect(QRectF(track.left(), track.top(), marker-track.left(), track.height()), 3, 3);
        painter.drawEllipse(QPointF(marker, track.center().y()), 5, 5);
        painter.setPen(QPen(QColor("#523958"), 2, Qt::DashLine));
        painter.drawLine(QPointF(threshold, 2), QPointF(threshold, 28));
        painter.setPen(QColor("#43566a"));
        painter.drawText(rect().adjusted(4, 22, -4, 0), Qt::AlignLeft | Qt::AlignBottom, "0");
        painter.drawText(rect().adjusted(4, 22, -4, 0), Qt::AlignRight | Qt::AlignBottom, "1");
    }
private:
    double m_percentile = 0, m_threshold = 0;
};

RiskSummaryView::RiskSummaryView()
{
    setObjectName("riskSummary");
    setWidgetResizable(true);
    setFrameShape(QFrame::NoFrame);
    auto* body = new QWidget;
    body->setObjectName("riskSummaryBody");
    body->setStyleSheet("QWidget#riskSummaryBody {background:#f6f8fa;}");
    auto* outer = new QVBoxLayout(body);
    outer->setContentsMargins(10, 8, 10, 8);
    m_empty = label("riskSummaryEmpty", "color:#344d63;padding:8px;");
    outer->addWidget(m_empty);
    m_result = new QWidget;
    auto* content = new QVBoxLayout(m_result);
    content->setContentsMargins(0,0,0,0);
    content->setSpacing(8);
    outer->addWidget(m_result);
    outer->addStretch();
    m_conclusions = new QBoxLayout(QBoxLayout::LeftToRight);
    content->addLayout(m_conclusions);
    auto card = [&](const QString& caption, const char* name, const char* valueName, const QString& color, QLabel*& value) {
        auto* frame = new QFrame;
        frame->setObjectName(name);
        frame->setStyleSheet(QString("QFrame#%1 {background:white;border:1px solid #d2dee7;border-left:4px solid %2;border-radius:4px;}").arg(name,color));
        auto* layout = new QVBoxLayout(frame);
        layout->setContentsMargins(12,7,12,8);
        layout->setSpacing(2);
        auto* title = label("caption", "color:#4c6578;");
        title->setText(caption);
        value = label(valueName,
                      "font-size:17px;font-weight:600;color:#183951;");
        layout->addWidget(title);
        layout->addWidget(value);
        m_conclusions->addWidget(frame, 1);
        return layout;
    };
    card(QStringLiteral("利用信号优先级"), "priorityCard", "summaryPriority", "#336993", m_priority);
    auto* support = card(QStringLiteral("决策证据支持程度"), "supportCard", "summarySupport", "#498178", m_support);
    m_supportNote = label("supportNote", "color:#465c6c;");
    support->addWidget(m_supportNote);
    m_driver = label("summaryDriver", "color:#19496b;font-size:16px;font-weight:600;");
    m_basis = label("summaryBasis", "color:#20384c;");
    m_metrics = label("summaryMetrics", "color:#163e52;font-weight:600;");
    m_plot = new PercentilePlot;
    m_provenance = label("driverProvenance", "color:#42586b;");
    m_gaps = label("summaryEvidenceNotes", "color:#785128;");
    m_snapshot = label("summarySnapshot", "color:#506174;");
    for (auto* item : {m_driver, m_basis, m_metrics}) content->addWidget(item);
    content->addWidget(m_plot);
    for (auto* item : {m_provenance, m_gaps, m_snapshot}) content->addWidget(item);
    setWidget(body);
}

void RiskSummaryView::resizeEvent(QResizeEvent* event)
{
    QScrollArea::resizeEvent(event);
    m_conclusions->setDirection(viewport()->width() < 510 || viewport()->height() < 190
        ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight);
}

bool RiskSummaryView::matches(const RiskEvidenceKey& key, const RiskEvidenceProfile& p, const RiskPriorityAssessment& a)
{
    return key == p.key && key == a.key && p.generatedAt == a.profileGeneratedAt;
}

void RiskSummaryView::clearResult(const QString& message)
{
    for (auto* item : {m_priority,m_support,m_supportNote,m_driver,m_basis,m_metrics,m_provenance,m_gaps,m_snapshot})
        item->clear();
    m_plot->hide();
    m_result->hide();
    m_empty->setText(message);
    m_empty->show();
}

void RiskSummaryView::showResult(const RiskEvidenceProfile& p, const RiskPriorityAssessment& a)
{
    using namespace PresentationText;
    m_empty->hide();
    m_result->show();
    m_priority->setText(priorityLabel(a.priority).section(" (", 0, 0));
    m_support->setText(supportLabel(a.support).section(" (", 0, 0).section(QChar(0xff1a), -1));
    switch (a.support) {
    case DecisionEvidenceSupport::Complete: m_supportNote->setText(QStringLiteral("当前判断所需证据齐备")); break;
    case DecisionEvidenceSupport::Partial: m_supportNote->setText(QStringLiteral("已有有效驱动，其他佐证有缺口")); break;
    case DecisionEvidenceSupport::Insufficient: m_supportNote->setText(QStringLiteral("缺少当前有效的利用信号")); break;
    }
    m_driver->setText(a.driverKind == PriorityDriverKind::None ? QStringLiteral("当前没有有效驱动")
        : priorityDriverLabel(a.driverKind) + QStringLiteral(" 驱动  ·  ") + a.driverCve);
    m_metrics->clear();
    m_metrics->hide();
    m_plot->hide();
    m_provenance->clear();
    if (a.driverKind != PriorityDriverKind::None) {
        m_provenance->setText(acquisitionLabel(a.driverAcquisition) + "  ·  " + effectiveFreshnessLabel(a.driverFreshness)
            + QStringLiteral("\n获取时间  ") + utc(a.driverKind == PriorityDriverKind::Kev ? a.kevFetchedAt : a.driverEpssFetchedAt));
    }
    switch (a.driverKind) {
    case PriorityDriverKind::Kev:
        m_basis->setText(QStringLiteral("该 CVE 已收录于 CISA 已知在野利用漏洞目录，当前有效的收录记录独立支持本次结论。\n目录版本  %1    发布日期  %2").arg(a.kevCatalogVersion,a.kevDateReleased));
        break;
    case PriorityDriverKind::Epss: {
        const QString threshold = decimal(a.epssPercentileThreshold);
        m_basis->setText(a.priority == PriorityClass::BelowResearchPercentileThreshold
            ? QStringLiteral("驱动 CVE 的百分位低于研究阈值。低于阈值仍可能被利用。")
            : QStringLiteral("驱动 CVE 的百分位达到或高于研究阈值。"));
        QStringList metrics;
        if (a.driverEpssProbability) metrics << QStringLiteral("EPSS 利用概率（Score / Probability）  %1\n该 CVE 未来 30 天被利用的估计概率").arg(decimal(*a.driverEpssProbability));
        if (a.driverEpssPercentile) {
            metrics << QStringLiteral("● EPSS 百分位（Percentile）  %1\n在 EPSS 评分中的相对位置\n┆ 研究阈值  %2").arg(decimal(*a.driverEpssPercentile), threshold);
            m_plot->setValues(*a.driverEpssPercentile,a.epssPercentileThreshold);
            m_plot->show();
        }
        m_metrics->setText(metrics.join('\n'));
        m_metrics->setVisible(!metrics.isEmpty());
        m_provenance->setText(QStringLiteral("评分日期  %1  ·  FIRST API %2\n").arg(a.driverEpssScoreDate.toString(Qt::ISODate),a.driverEpssApiVersion) + m_provenance->text());
        break;
    }
    case PriorityDriverKind::None:
        m_basis->setText(QStringLiteral("当前没有有效 KEV 收录记录或可用于决策的 EPSS 评分。"));
        break;
    }
    m_provenance->setVisible(!m_provenance->text().isEmpty());
    m_gaps->setText(evidenceNotes(p,a));
    m_gaps->setVisible(!m_gaps->text().isEmpty());
    m_snapshot->setText(QStringLiteral("快照生成  %1\n决策评估  %2   ·   Rules v%3").arg(utc(p.generatedAt),utc(a.evaluatedAt)).arg(a.rulesVersion));
}
