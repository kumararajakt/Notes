#pragma once

#include <QColor>
#include <QObject>
#include <QPointer>
#include <QQuickTextDocument>
#include <QString>
#include <QTextCharFormat>
#include <QTextDocument>
#include <QVariantMap>

namespace notes {

class InlineFormatController : public QObject
{
    Q_OBJECT

    Q_PROPERTY(QQuickTextDocument *textDocument READ quickTextDocument WRITE setQuickTextDocument NOTIFY textDocumentChanged)
    Q_PROPERTY(QString blockType READ blockType WRITE setBlockType NOTIFY blockTypeChanged)
    Q_PROPERTY(QString markdownText READ markdownText WRITE setMarkdownText NOTIFY markdownTextChanged)
    Q_PROPERTY(int revision READ revision WRITE setRevision NOTIFY revisionChanged)
    Q_PROPERTY(bool enableMarkdownShortcuts READ enableMarkdownShortcuts WRITE setEnableMarkdownShortcuts NOTIFY settingsChanged)

    // Theme tokens (passed from QML Theme)
    Q_PROPERTY(QColor textColor READ textColor WRITE setTextColor NOTIFY themeChanged)
    Q_PROPERTY(QColor accentColor READ accentColor WRITE setAccentColor NOTIFY themeChanged)
    Q_PROPERTY(QColor codeBackground READ codeBackground WRITE setCodeBackground NOTIFY themeChanged)
    Q_PROPERTY(QColor highlightBackground READ highlightBackground WRITE setHighlightBackground NOTIFY themeChanged)
    Q_PROPERTY(QString monoFontFamily READ monoFontFamily WRITE setMonoFontFamily NOTIFY themeChanged)

    // Live selection state for FloatingFormatBar & FloatingFootbar
    Q_PROPERTY(bool selectionBold READ selectionBold NOTIFY selectionStateChanged)
    Q_PROPERTY(bool selectionItalic READ selectionItalic NOTIFY selectionStateChanged)
    Q_PROPERTY(bool selectionUnderline READ selectionUnderline NOTIFY selectionStateChanged)
    Q_PROPERTY(bool selectionStrike READ selectionStrike NOTIFY selectionStateChanged)
    Q_PROPERTY(bool selectionCode READ selectionCode NOTIFY selectionStateChanged)
    Q_PROPERTY(bool selectionHighlight READ selectionHighlight NOTIFY selectionStateChanged)
    Q_PROPERTY(QString selectionLinkHref READ selectionLinkHref NOTIFY selectionStateChanged)

public:
    enum CustomProperty {
        PropInlineCode = QTextFormat::UserProperty + 101,
        PropHighlight = QTextFormat::UserProperty + 102,
        PropLinkHref = QTextFormat::UserProperty + 103,
        PropTagChip = QTextFormat::UserProperty + 104,
        PropUnderline = QTextFormat::UserProperty + 105
    };

    explicit InlineFormatController(QObject *parent = nullptr);

    QQuickTextDocument *quickTextDocument() const { return m_quickDoc; }
    void setQuickTextDocument(QQuickTextDocument *doc);

    // Direct C++ entry point (also used by unit tests)
    void attachQTextDocument(QTextDocument *doc);
    QTextDocument *document() const { return m_doc; }

    QString blockType() const { return m_blockType; }
    void setBlockType(const QString &type);

    QString markdownText() const { return m_markdownText; }
    void setMarkdownText(const QString &md);

    int revision() const { return m_revision; }
    void setRevision(int rev);

    bool enableMarkdownShortcuts() const { return m_enableShortcuts; }
    void setEnableMarkdownShortcuts(bool enable);

    QColor textColor() const { return m_textColor; }
    void setTextColor(const QColor &c);

    QColor accentColor() const { return m_accentColor; }
    void setAccentColor(const QColor &c);

    QColor codeBackground() const { return m_codeBg; }
    void setCodeBackground(const QColor &c);

    QColor highlightBackground() const { return m_highlightBg; }
    void setHighlightBackground(const QColor &c);

    QString monoFontFamily() const { return m_monoFont; }
    void setMonoFontFamily(const QString &family);

    bool selectionBold() const { return m_selBold; }
    bool selectionItalic() const { return m_selItalic; }
    bool selectionUnderline() const { return m_selUnderline; }
    bool selectionStrike() const { return m_selStrike; }
    bool selectionCode() const { return m_selCode; }
    bool selectionHighlight() const { return m_selHighlight; }
    QString selectionLinkHref() const { return m_selLinkHref; }

    // Selection inspection & WYSIWYG formatting actions
    Q_INVOKABLE void inspectSelection(int start, int end);
    Q_INVOKABLE void toggleBold(int start, int end);
    Q_INVOKABLE void toggleItalic(int start, int end);
    Q_INVOKABLE void toggleUnderline(int start, int end);
    Q_INVOKABLE void toggleStrikethrough(int start, int end);
    Q_INVOKABLE void toggleInlineCode(int start, int end);
    Q_INVOKABLE void toggleHighlight(int start, int end);
    Q_INVOKABLE void applyLink(int start, int end, const QString &href);
    Q_INVOKABLE void removeLink(int start, int end);

    // Markdown serialization & split helpers
    Q_INVOKABLE QString serializeMarkdown() const;
    Q_INVOKABLE QVariantMap splitMarkdownAt(int cursorPos) const;
    Q_INVOKABLE bool tryEnterShortcut();
    Q_INVOKABLE QString linkAtPosition(int pos) const;

signals:
    void textDocumentChanged();
    void blockTypeChanged();
    void markdownTextChanged();
    void revisionChanged();
    void settingsChanged();
    void themeChanged();
    void selectionStateChanged();

    void markdownEdited(const QString &newMarkdown);
    void blockTypeTriggered(const QString &newBlockType,
                            const QString &remainingMarkdown,
                            bool checked,
                            const QString &codeLanguage);
    void cursorPositionRequested(int position);

private:
    struct FormatStyle {
        bool bold = false;
        bool italic = false;
        bool underline = false;
        bool strike = false;
        bool code = false;
        bool highlight = false;
        QString linkHref;

        bool operator==(const FormatStyle &other) const = default;
    };

    void hydrateFromMarkdown(const QString &md);
    QTextCharFormat buildCharFormat(const FormatStyle &style) const;
    static FormatStyle extractStyle(const QTextCharFormat &fmt);
    QString serializeRange(int fromPos, int toPos) const;
    void styleInlineTags();
    bool tryApplyBlockPrefixShortcut();
    bool tryApplyInlineShortcut(int triggerSpacePos);
    void emitEditedMarkdown();
    void onContentsChanged();

    QPointer<QQuickTextDocument> m_quickDoc;
    QPointer<QTextDocument> m_doc;

    QString m_blockType = QStringLiteral("paragraph");
    QString m_markdownText;
    QString m_prevPlainText;
    int m_revision = -1;
    bool m_hydratedOnce = false;
    bool m_enableShortcuts = true;
    bool m_isApplyingInternal = false;

    QColor m_textColor = QColor(QStringLiteral("#222222"));
    QColor m_accentColor = QColor(QStringLiteral("#3b82f6"));
    QColor m_codeBg = QColor(0, 0, 0, 18);
    QColor m_highlightBg = QColor(255, 224, 102, 110);
    QString m_monoFont = QStringLiteral("Monospace");

    bool m_selBold = false;
    bool m_selItalic = false;
    bool m_selUnderline = false;
    bool m_selStrike = false;
    bool m_selCode = false;
    bool m_selHighlight = false;
    QString m_selLinkHref;
};

} // namespace notes
