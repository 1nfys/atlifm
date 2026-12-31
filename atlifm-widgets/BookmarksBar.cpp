#include "BookmarksBar.hpp"
#include "../atlifm-core/Icons.hpp"
#include "../atlifm-theme/Theme.hpp"
#include "../atlifm-core/XdgUtils.hpp"
#include "../atlifm-dnd/DragDropHandler.hpp"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QPainter>
#include <QFontMetrics>
#include <QFontMetricsF>
#include <QMenu>
#include <QMouseEvent>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QApplication>
#include <QClipboard>
#include <QPointer>
#include <QStyledItemDelegate>
#include <QSocketNotifier>
#include <QTimer>
#include <QProcess>
#include <fcntl.h>
#include <unistd.h>

namespace {
QByteArray readProcSnapshot() {
    QByteArray snap;
    auto appendFile = [&snap](const char* path) {
        QFile f(QString::fromLatin1(path));
        if (f.open(QIODevice::ReadOnly)) {
            snap.append(f.readAll());
        }
        snap.append('\0');
    };
    appendFile("/proc/partitions");
    appendFile("/proc/self/mountinfo");
    return snap;
}
}

namespace Widgets {

void BookmarksListWidget::mousePressEvent(QMouseEvent* event) {
    if (event->button() == Qt::RightButton) {
        QListWidgetItem* item = itemAt(event->pos());
        if (item && !item->data(Qt::UserRole + 2).toBool()) {
            emit itemRightClicked(event->globalPosition().toPoint(), item);
            event->accept();
            return; // меню сразу по клику, активную папку не меняет
        }
    } else if (event->button() == Qt::MiddleButton) {
        QListWidgetItem* item = itemAt(event->pos());
        if (item && !item->data(Qt::UserRole + 2).toBool()) {
            emit itemMiddleClicked(item);
            event->accept();
            return;
        }
    }
    QListWidget::mousePressEvent(event);
}

class BookmarkItemDelegate : public QStyledItemDelegate {
    Q_OBJECT
public:
    explicit BookmarkItemDelegate(QObject* parent = nullptr)
        : QStyledItemDelegate(parent) {}

    void setContextMenuRow(int row) { m_contextMenuRow = row; }
    int contextMenuRow() const { return m_contextMenuRow; }

    void setActiveRow(int row) { m_activeRow = row; }
    int activeRow() const { return m_activeRow; }

    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override {
        bool isSep = index.data(Qt::UserRole + 2).toBool();
        if (isSep) {
            painter->save();
            int y = option.rect.center().y();
            painter->setPen(QPen(Theme::Colors::Border(), 1));
            painter->drawLine(option.rect.left() + 10, y, option.rect.right() - 10, y);
            painter->restore();
            return;
        }

        painter->save();
        painter->setRenderHint(QPainter::Antialiasing, false);

        QRect r = option.rect.adjusted(3, 1, -3, -1);
        bool isHovered = (option.state & QStyle::State_MouseOver);
        bool isContextMenu = (index.row() == m_contextMenuRow);
        bool isActiveFolder = (index.row() == m_activeRow);
        bool isMounted = index.data(Qt::UserRole + 4).isNull() ? true : index.data(Qt::UserRole + 4).toBool();

        QColor fgColor = isMounted ? Theme::Colors::Text() : Theme::Colors::Subtext();

        if (isContextMenu) {
            painter->fillRect(r, Theme::Colors::DropBg());
            painter->setPen(QPen(Theme::Colors::DropBorder(), 1));
            painter->drawRect(r.adjusted(0, 0, -1, -1));
            fgColor = Theme::Colors::DropBorder();
        } else if (isActiveFolder) {
            painter->fillRect(r, Theme::Colors::SelectionBg());
            fgColor = Theme::Colors::SelectionFg();
        } else if (isHovered) {
            painter->fillRect(r, Theme::Colors::HoverBg());
        }

        painter->setFont(option.font);
        painter->setPen(fgColor);
        const QString glyph = index.data(Qt::UserRole + 3).toString();
        if (!glyph.isEmpty() && r.width() < 78) {
            // узкая панель: рисуем только глиф по центру строки
            // центрируются чернила глифа по tightboundingrect, т.к. глифы nerd шире своей ячейки и прижаты к верху
            painter->setFont(Theme::getIconFont(Theme::getMonospaceFont(12)));
            const QFontMetricsF fm(painter->font());
            const QRectF ink = fm.tightBoundingRect(glyph);
            // центр через qrectf: qrect::center() на чётной ширине округляет вниз, иконки уезжали на 1px
            const QPointF cellCenter = QRectF(r).center();
            painter->drawText(QPointF(cellCenter.x() - ink.center().x(),
                                      cellCenter.y() - ink.center().y()), glyph);
            painter->restore();
            return;
        }
        QRect textRect = option.rect.adjusted(10, 0, -5, 0);
        QString text = index.data(Qt::DisplayRole).toString();
        if (!glyph.isEmpty() && text.startsWith(glyph)) {
            const QFont iconFont = Theme::getIconFont(option.font);
            const QFontMetrics iconFm(iconFont);
            const QString label = text.mid(glyph.size()).trimmed();
            painter->setFont(iconFont);
            painter->drawText(textRect, Qt::AlignVCenter | Qt::AlignLeft, glyph);
            const int gap = std::max(6, iconFm.horizontalAdvance(QStringLiteral(" ")));
            QRect labelRect = textRect.adjusted(iconFm.horizontalAdvance(glyph) + gap, 0, 0, 0);
            painter->setFont(option.font);
            painter->drawText(labelRect, Qt::AlignVCenter | Qt::AlignLeft, label);
        } else {
            painter->drawText(textRect, Qt::AlignVCenter | Qt::AlignLeft, text);
        }

        painter->restore();
    }

    QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const override {
        if (index.data(Qt::UserRole + 2).toBool()) {
            return QSize(0, 12);
        }
        // компактный ритм строк
        return QSize(0, QFontMetrics(option.font).height() + 4);
    }

private:
    int m_contextMenuRow{-1};
    int m_activeRow{-1};
};

BookmarksBar::BookmarksBar(QWidget* parent)
    : QWidget(parent) {
    setAcceptDrops(true);
    setupUi();
    refresh();

#if defined(Q_OS_LINUX)
    m_mountInfoFd = ::open("/proc/self/mountinfo", O_RDONLY | O_CLOEXEC);
    if (m_mountInfoFd < 0) {
        m_mountInfoFd = ::open("/proc/mounts", O_RDONLY | O_CLOEXEC);
    }
    if (m_mountInfoFd >= 0) {
        m_mountNotifier = new QSocketNotifier(m_mountInfoFd, QSocketNotifier::Exception, this);
        connect(m_mountNotifier, &QSocketNotifier::activated, this, [this]() {
            if (m_mountInfoFd >= 0) {
                ::lseek(m_mountInfoFd, 0, SEEK_SET);
                char buf[128];
                const auto n = ::read(m_mountInfoFd, buf, sizeof(buf));
                (void)n;
            }
            if (m_mountDebounceTimer) {
                m_mountDebounceTimer->start();
            } else {
                refresh();
            }
        });
    }
#endif

    m_mountDebounceTimer = new QTimer(this);
    m_mountDebounceTimer->setSingleShot(true);
    m_mountDebounceTimer->setInterval(150);
    connect(m_mountDebounceTimer, &QTimer::timeout, this, &BookmarksBar::refresh);

    m_mountPollTimer = new QTimer(this);
    m_mountPollTimer->setInterval(2000);
    connect(m_mountPollTimer, &QTimer::timeout, this, [this]() {
        const QByteArray snap = readProcSnapshot();
        if (snap != m_lastProcSnapshot) {
            refresh();
        }
    });
    m_mountPollTimer->start();
}

BookmarksBar::~BookmarksBar() {
    if (m_mountNotifier) {
        m_mountNotifier->setEnabled(false);
    }
    if (m_mountInfoFd >= 0) {
        ::close(m_mountInfoFd);
        m_mountInfoFd = -1;
    }
}

QSize BookmarksBar::sizeHint() const {
    return QSize(160, 400);
}

QSize BookmarksBar::minimumSizeHint() const {
    return QSize(36, 40);
}

void BookmarksBar::setupUi() {
    auto mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(0, 0, 0, 0);
    mainLayout->setSpacing(0);

    using namespace Theme::Colors;

    m_listWidget = new BookmarksListWidget(this);
    m_listWidget->setFont(Theme::getMonospaceFont(11));
    m_listWidget->setFrameShape(QFrame::NoFrame);
    m_delegate = new BookmarkItemDelegate(this);
    m_listWidget->setItemDelegate(m_delegate);
    m_listWidget->setFocusPolicy(Qt::NoFocus);
    // скроллбары убраны, прокрутка колесом
    m_listWidget->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_listWidget->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_listWidget->setContextMenuPolicy(Qt::NoContextMenu);
    m_listWidget->setAcceptDrops(false);

    m_listWidget->setStyleSheet(QString(R"(
        QListWidget {
            background-color: %1;
            border: none;
            padding: 0px;
            margin: 0px;
        }
        QListWidget QScrollBar:vertical {
            background: %1;
            width: 5px;
            margin: 0px;
            border: none;
        }
        QListWidget QScrollBar::handle:vertical {
            background: %2;
            min-height: 20px;
            border-radius: 0px;
        }
        QListWidget QScrollBar::handle:vertical:hover {
            background: %3;
        }
        QListWidget QScrollBar::add-line:vertical,
        QListWidget QScrollBar::sub-line:vertical,
        QListWidget QScrollBar::add-page:vertical,
        QListWidget QScrollBar::sub-page:vertical {
            height: 0px;
            background: transparent;
        }
    )")
        .arg(Base().name())
        .arg(Surface1().name())
        .arg(Surface2().name()));

    connect(m_listWidget, &QListWidget::itemClicked, this, &BookmarksBar::onItemClicked);
    connect(m_listWidget, &BookmarksListWidget::itemMiddleClicked, this, [this](QListWidgetItem* item) {
        if (!item || item->data(Qt::UserRole + 2).toBool()) return;
        const bool isMounted = item->data(Qt::UserRole + 4).isNull() ? true : item->data(Qt::UserRole + 4).toBool();
        if (!isMounted) {
            const QString devPath = item->data(Qt::UserRole + 5).toString();
            if (!devPath.isEmpty()) mountDrive(devPath, true);
            return;
        }
        QString pathStr = item->data(Qt::UserRole).toString();
        if (!pathStr.isEmpty()) {
            emit openInNewTabRequested(std::filesystem::path(pathStr.toUtf8().toStdString()));
        }
    });
    connect(m_listWidget, &BookmarksListWidget::itemRightClicked, this, [this](const QPoint& globalPos, QListWidgetItem* item) {
        if (!item || item->data(Qt::UserRole + 2).toBool()) return;
        const bool itemMounted = item->data(Qt::UserRole + 4).isNull() ? true : item->data(Qt::UserRole + 4).toBool();
        const QString devPath = item->data(Qt::UserRole + 5).toString();
        QString pathStr = item->data(Qt::UserRole).toString();
        if (itemMounted && pathStr.isEmpty()) return;
        if (!itemMounted && devPath.isEmpty()) return;

        int row = m_listWidget->row(item);
        m_delegate->setContextMenuRow(row);
        m_listWidget->viewport()->update();

        QMenu menu(this);
        menu.setFont(Theme::getMonospaceFont(9));
        menu.setStyleSheet(Theme::getApplicationStyleSheet());

        connect(&menu, &QMenu::aboutToHide, this, [this]() {
            m_delegate->setContextMenuRow(-1);
            m_listWidget->viewport()->update();
        });

        if (!itemMounted) {
            auto actMount = menu.addAction("\U000F05D3 Mount");
            connect(actMount, &QAction::triggered, this, [this, devPath]() {
                mountDrive(devPath, false);
            });
            auto actMountTab = menu.addAction("\U000F04E6 Mount in New Tab");
            connect(actMountTab, &QAction::triggered, this, [this, devPath]() {
                mountDrive(devPath, true);
            });
            menu.addSeparator();
            auto actCopyDev = menu.addAction("\U000F0337 Copy Device Path");
            connect(actCopyDev, &QAction::triggered, this, [devPath]() {
                QApplication::clipboard()->setText(devPath);
            });
            menu.exec(globalPos);
            m_delegate->setContextMenuRow(-1);
            m_listWidget->viewport()->update();
            return;
        }

        std::filesystem::path p(pathStr.toUtf8().toStdString());
        bool isUserBm = item->data(Qt::UserRole + 1).toBool();

        auto actOpen = menu.addAction("\U000F0214 Open\tEnter");
        connect(actOpen, &QAction::triggered, this, [this, p]() {
            emit navigateRequested(p);
        });

        auto actNewTab = menu.addAction("\U000F04E6 Open in New Tab\tCtrl+T");
        connect(actNewTab, &QAction::triggered, this, [this, p]() {
            emit openInNewTabRequested(p);
        });

        menu.addSeparator();

        auto actCopyPath = menu.addAction("\U000F0337 Copy Path\tCtrl+Shift+C");
        connect(actCopyPath, &QAction::triggered, this, [this, p]() {
            emit copyPathRequested(p);
        });

        if (Core::XdgUtils::isInsideTrash(p)) {
            auto actClear = menu.addAction("\U000F0A7A Clear Bin");
            connect(actClear, &QAction::triggered, this, [this]() {
                emit trashClearRequested();
            });
        }

        auto actProps = menu.addAction("\U000F02FD Properties\tAlt+Enter");
        connect(actProps, &QAction::triggered, this, [this, p]() {
            // свойства с блоком disk usage открывает millerviewcontainer как внутреннее окно в центре
            emit propertiesRequested(p);
        });

        bool isRemovableDrive = false;
        for (const auto& d : m_drives) {
            if (!d.path.empty() && d.path == p && p != std::filesystem::path("/")) {
                isRemovableDrive = true;
                break;
            }
        }
        const bool isMounted = (p != std::filesystem::path("/")) &&
                               (isRemovableDrive || Core::XdgUtils::isPathMounted(p));
        if (isMounted) {
            menu.addSeparator();
            auto actUnmount = menu.addAction("\U000F05D3 Unmount");
            connect(actUnmount, &QAction::triggered, this, [this, p]() {
                unmountDrive(p);
            });
        }

        if (isUserBm) {
            menu.addSeparator();
            auto actRemove = menu.addAction("\U000F0A79 Remove Bookmark\tDel");
            connect(actRemove, &QAction::triggered, this, [this, p]() {
                emit removeBookmarkRequested(p);
            });
        }

        menu.exec(globalPos);

        m_delegate->setContextMenuRow(-1);
        m_listWidget->viewport()->update();
    });

    mainLayout->addWidget(m_listWidget, 1);
}

void BookmarksBar::mountDrive(const QString& devicePath, bool openInNewTab) {
    QString mountPoint;
    QString err;
    const bool ok = Core::XdgUtils::mountDevice(devicePath, mountPoint, err, window());
    refresh();
    if (ok && !mountPoint.isEmpty()) {
        emit messageEmitted(QStringLiteral("Mounted %1 at %2").arg(devicePath, mountPoint), false);
        const std::filesystem::path p(mountPoint.toUtf8().toStdString());
        if (openInNewTab) {
            emit openInNewTabRequested(p);
        } else {
            emit navigateRequested(p);
        }
    } else if (!ok) {
        if (err.contains(QStringLiteral("cancelled"), Qt::CaseInsensitive)) {
            emit messageEmitted(QStringLiteral("Mount cancelled"), false);
        } else {
            const QString msg = err.isEmpty()
                ? QStringLiteral("Failed to mount %1").arg(devicePath)
                : QStringLiteral("Mount failed: %1").arg(err);
            emit messageEmitted(msg, true);
        }
    }
}

void BookmarksBar::unmountDrive(const std::filesystem::path& path) {
    const QString pathStr = QString::fromUtf8(path.c_str());
    const char* home = std::getenv("HOME");
    const std::filesystem::path homePath = home ? home : "/";

    if (!m_activeDir.empty()) {
        QString activeStr = QString::fromUtf8(m_activeDir.c_str());
        if (activeStr == pathStr || activeStr.startsWith(pathStr + QLatin1Char('/'))) {
            emit navigateRequested(homePath);
            QApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
        }
    }

    QString err;
    const bool ok = Core::XdgUtils::unmountPath(path, err, window());
    if (ok) {
        emit driveUnmounted(path);
        refresh();
        emit messageEmitted(QStringLiteral("Unmounted %1").arg(pathStr), false);
    } else {
        refresh();
        if (err.contains(QStringLiteral("cancelled"), Qt::CaseInsensitive)) {
            emit messageEmitted(QStringLiteral("Unmount cancelled"), false);
        } else {
            const QString msg = err.isEmpty()
                ? QStringLiteral("Failed to unmount %1").arg(pathStr)
                : QStringLiteral("Unmount failed: %1").arg(err);
            emit messageEmitted(msg, true);
        }
    }
}

void BookmarksBar::refresh() {
    if (m_delegate && m_delegate->contextMenuRow() >= 0) {
        if (m_mountDebounceTimer) m_mountDebounceTimer->start(500);
        return;
    }
    using namespace Theme::Colors;
    if (m_listWidget) {
        m_listWidget->setStyleSheet(QString(R"(
            QListWidget {
                background-color: %1;
                border: none;
                padding: 0px;
                margin: 0px;
            }
            QListWidget QScrollBar:vertical {
                background: %1;
                width: 5px;
                margin: 0px;
                border: none;
            }
            QListWidget QScrollBar::handle:vertical {
                background: %2;
                min-height: 20px;
                border-radius: 0px;
            }
            QListWidget QScrollBar::handle:vertical:hover {
                background: %3;
            }
            QListWidget QScrollBar::add-line:vertical,
            QListWidget QScrollBar::sub-line:vertical,
            QListWidget QScrollBar::add-page:vertical,
            QListWidget QScrollBar::sub-page:vertical {
                height: 0px;
                background: transparent;
            }
        )")
            .arg(Mantle().name())
            .arg(Surface1().name())
            .arg(Surface2().name()));
    }
    m_lastProcSnapshot = readProcSnapshot();
    m_places = Core::BookmarksManager::loadPlaces();
    m_drives = Core::BookmarksManager::loadDrives();
    m_userBookmarks = Core::BookmarksManager::loadUserBookmarks(&m_places, &m_drives);
    populateItems();
    if (!m_activeDir.empty()) {
        setActiveDirectory(m_activeDir);
    }
}

void BookmarksBar::setActiveDirectory(const std::filesystem::path& path) {
    m_activeDir = path;
    int bestRow = -1;
    size_t longestMatchLen = 0;

    std::error_code ec;
    std::filesystem::path canonicalActive = std::filesystem::canonical(path, ec);
    if (ec) canonicalActive = path;

    for (int i = 0; i < m_listWidget->count(); ++i) {
        auto item = m_listWidget->item(i);
        if (!item || item->data(Qt::UserRole + 2).toBool()) continue;
        const QString itemPathStr = item->data(Qt::UserRole).toString();
        if (itemPathStr.isEmpty()) continue;
        std::filesystem::path itemPath(itemPathStr.toUtf8().toStdString());

        if (std::filesystem::equivalent(canonicalActive, itemPath, ec)) {
            bestRow = i;
            break;
        }

        std::filesystem::path canonicalItem = std::filesystem::canonical(itemPath, ec);
        if (ec) canonicalItem = itemPath;

        if (canonicalActive == canonicalItem) {
            bestRow = i;
            break;
        }

        std::string actStr = canonicalActive.string();
        std::string itmStr = canonicalItem.string();
        if (itmStr != "/" && actStr.rfind(itmStr, 0) == 0) {
            if (actStr.size() == itmStr.size() || actStr[itmStr.size()] == '/') {
                if (itmStr.length() > longestMatchLen) {
                    longestMatchLen = itmStr.length();
                    bestRow = i;
                }
            }
        }
    }

    m_delegate->setActiveRow(bestRow);
    m_listWidget->viewport()->update();
}

void BookmarksBar::populateItems() {
    m_listWidget->clear();

    auto addSeparatorItem = [this]() {
        auto sep = new QListWidgetItem(m_listWidget);
        sep->setFlags(Qt::NoItemFlags);
        sep->setData(Qt::UserRole + 2, true);
        sep->setSizeHint(QSize(0, 12));
    };

    auto addItem = [this](const Core::BookmarkItem& b, bool isUserBookmark) {
        auto item = new QListWidgetItem(m_listWidget);
        const QString glyph = Icons::resolveBookmarkGlyph(b.title, b.path, b.iconGlyph);
        item->setText(QString("%1  %2").arg(glyph, b.title));
        item->setData(Qt::UserRole, QString::fromUtf8(b.path.c_str()));
        item->setData(Qt::UserRole + 1, isUserBookmark);
        item->setData(Qt::UserRole + 2, false);
        item->setData(Qt::UserRole + 3, glyph);
        item->setData(Qt::UserRole + 4, b.isMounted);
        item->setData(Qt::UserRole + 5, b.devicePath);
        QString tip;
        if (!b.isMounted && !b.devicePath.isEmpty()) {
            tip = b.devicePath;
            if (!b.extraInfo.isEmpty()) tip += QString(" (%1)").arg(b.extraInfo);
            tip += QStringLiteral("\nClick to mount");
        } else {
            tip = QString::fromUtf8(b.path.c_str());
            if (!b.extraInfo.isEmpty() && b.extraInfo != "~") {
                tip += QString(" (%1)").arg(b.extraInfo);
            }
        }
        item->setToolTip(tip);
    };

    // places, системные папки
    for (const auto& b : m_places) {
        addItem(b, false);
    }

    // drives, все разделы (смонтированные и несмонтированные)
    if (!m_drives.empty()) {
        if (m_listWidget->count() > 0) {
            addSeparatorItem();
        }
        for (const auto& b : m_drives) {
            addItem(b, false);
        }
    }

    // bookmarks, закладки пользователя
    if (!m_userBookmarks.empty()) {
        if (m_listWidget->count() > 0) {
            addSeparatorItem();
        }
        for (const auto& b : m_userBookmarks) {
            addItem(b, true);
        }
    }
}

void BookmarksBar::paintEvent(QPaintEvent* /*event*/) {
    QPainter painter(this);
    // фон как у списков файлов (base), сайдбар это крайняя колонка miller, а не отдельная панель
    painter.fillRect(rect(), Theme::Colors::Base());
}

void BookmarksBar::resizeEvent(QResizeEvent* event) {
    QWidget::resizeEvent(event);
    // шрифт уменьшается вместе с панелью, чтобы подписи влезли
    int w = width();
    int pt = (w < 130) ? 8 : ((w < 160) ? 9 : 11);
    QFont f = Theme::getMonospaceFont(pt);
    if (m_listWidget && m_listWidget->font() != f) {
        m_listWidget->setFont(f);
        m_listWidget->doItemsLayout();
    }
}

void BookmarksBar::onItemClicked(QListWidgetItem* item) {
    if (!item || item->data(Qt::UserRole + 2).toBool()) return;
    const bool isMounted = item->data(Qt::UserRole + 4).isNull() ? true : item->data(Qt::UserRole + 4).toBool();
    if (!isMounted) {
        const QString devPath = item->data(Qt::UserRole + 5).toString();
        if (!devPath.isEmpty()) mountDrive(devPath, false);
        return;
    }
    QString pathStr = item->data(Qt::UserRole).toString();
    if (pathStr.isEmpty()) return;

    std::filesystem::path p(pathStr.toUtf8().toStdString());
    std::error_code ec;
    if (std::filesystem::is_directory(p, ec)) {
        emit navigateRequested(p);
    } else if (std::filesystem::exists(p, ec)) {
        Core::XdgUtils::openWithDefault(p);
    }
}

void BookmarksBar::onCustomContextMenu(const QPoint& /*pos*/) {
    // обрабатывается в bookmarkslistwidget::mousepressevent через itemrightclicked
}

void BookmarksBar::onAddCurrentClicked() {
    if (!m_activeDir.empty()) {
        addBookmark(m_activeDir);
    }
}

void BookmarksBar::addBookmark(const std::filesystem::path& path, const QString& title) {
    std::string t = title.isEmpty() ? path.filename().string() : title.toUtf8().toStdString();
    if (t.empty()) t = path.string();

    Core::BookmarksManager::addBookmark(path, QString::fromUtf8(t.c_str()));
    refresh();
}

void BookmarksBar::dragEnterEvent(QDragEnterEvent* event) {
    if (Dnd::DragDropHandler::canAcceptDrop(event->mimeData())) {
        Dnd::DragDropHandler::acceptDrag(event);
    } else {
        event->ignore();
    }
}

void BookmarksBar::dragMoveEvent(QDragMoveEvent* event) {
    if (Dnd::DragDropHandler::canAcceptDrop(event->mimeData())) {
        Dnd::DragDropHandler::acceptDrag(event);
    } else {
        event->ignore();
    }
}

void BookmarksBar::dragLeaveEvent(QDragLeaveEvent* event) {
    event->accept();
}

void BookmarksBar::dropEvent(QDropEvent* event) {
    if (!Dnd::DragDropHandler::canAcceptDrop(event->mimeData())) {
        event->ignore();
        return;
    }

    QPoint listPos = m_listWidget->mapFrom(this, event->position().toPoint());
    QListWidgetItem* item = m_listWidget->itemAt(listPos);

    if (item && !item->data(Qt::UserRole + 2).toBool()) {
        QString destStr = item->data(Qt::UserRole).toString();
        if (!destStr.isEmpty()) {
            std::filesystem::path dest(destStr.toUtf8().toStdString());
            std::error_code ec;
            if (std::filesystem::is_directory(dest, ec)) {
                auto paths = Dnd::DragDropHandler::extractPaths(event->mimeData());
                if (!paths.empty()) {
                    const Qt::DropAction action = Dnd::DragDropHandler::effectiveAction(event);
                    event->setDropAction(action);
                    emit filesDropped(paths, dest, action, event->modifiers());
                    event->accept();
                    return;
                }
                QPointer<BookmarksBar> guard(this);
                if (Dnd::DragDropHandler::handleMimeDrop(event->mimeData(), dest,
                                                             event->proposedAction(), event->modifiers(),
                                                             this, [guard]() { if (guard) guard->refresh(); })) {
                    event->acceptProposedAction();
                    return;
                }
            }
        }
    }

    event->ignore();
}

}

#include "BookmarksBar.moc"
