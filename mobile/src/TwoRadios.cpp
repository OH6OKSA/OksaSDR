#include "TwoRadios.h"

#include "MobileEngine.h"

#include <QElapsedTimer>
#include <QLoggingCategory>
#include <QQmlApplicationEngine>
#include <QQmlComponent>
#include <QQuickItem>
#include <QQuickWindow>

#include <algorithm>
#include <utility>

Q_DECLARE_LOGGING_CATEGORY(lcMobile)

namespace AetherSDR::mobile {

TwoRadios::TwoRadios(MobileEngine* first, QQmlApplicationEngine* qml, std::function<void(QQmlEngine*, MobileEngine*)> prepare,
                     QObject* parent)
    : QObject(parent)
    , m_first(first)
    , m_firstQml(qml)
    , m_prepare(std::move(prepare))
{
    connect(first, &MobileEngine::secondRadioWanted, this, &TwoRadios::open);
    // Not from inside the button of the page that goes.
    connect(first, &MobileEngine::secondRadioEndWanted, this, &TwoRadios::close, Qt::QueuedConnection);
    connect(first, &MobileEngine::connectionStateChanged, this, &TwoRadios::followFirst, Qt::QueuedConnection);
    watch(first);
}

TwoRadios::~TwoRadios()
{
    close();
}

void TwoRadios::watch(MobileEngine* engine)
{
    connect(engine, &MobileEngine::pageWanted, this, [this, engine] { show(engine); });
    connect(engine, &MobileEngine::displayWanted, this, [this, engine](QQuickItem* slot) { place(engine, slot); });
}

QQuickItem* TwoRadios::pagesParent() const
{
    return m_firstPage ? m_firstPage->parentItem() : nullptr;
}

void TwoRadios::open(const QString& name, const QString& address)
{
    if (m_second) {
        return;
    }
    if (!m_firstPage) {
        for (QObject* root : m_firstQml->rootObjects()) {
            if (auto* page = root->findChild<QQuickItem*>(QStringLiteral("radioPages"))) {
                m_firstPage = page;
                // The second page has the first one's place, with the window,
                // the device's bars and the on-screen keyboard.
                connect(page, &QQuickItem::widthChanged, this, &TwoRadios::followRoom);
                connect(page, &QQuickItem::heightChanged, this, &TwoRadios::followRoom);
            }
        }
    }
    if (!m_firstPage) {
        qCWarning(lcMobile) << "two radios: no page to put the second one beside";
        return;
    }
    QElapsedTimer clock;
    clock.start();
    m_second = std::make_unique<MobileEngine>(m_first, nullptr);
    m_secondQml = std::make_unique<QQmlApplicationEngine>();
    m_prepare(m_secondQml.get(), m_second.get());
    QQmlComponent component(m_secondQml.get());
    component.loadFromModule("AetherMobile", "SecondRadio");
    auto* page = qobject_cast<QQuickItem*>(component.create());
    if (!page) {
        qCWarning(lcMobile).noquote() << "two radios: the second page was not made:" << component.errorString();
        m_secondQml.reset();
        m_second.reset();
        return;
    }
    m_secondPage = page;
    page->setParent(m_secondQml.get());
    page->setVisible(false);
    page->setParentItem(pagesParent());
    followRoom();
    m_first->setPeer(m_second.get());
    watch(m_second.get());
    m_wasConnected = false;
    MobileEngine* second = m_second.get();
    connect(second, &MobileEngine::connectionStateChanged, this, [this, second] {
        const QString state = second->connectionState();
        if (state == QLatin1String("connected")) {
            // The first time: the operator asked for it, so it comes into view.
            if (!std::exchange(m_wasConnected, true)) {
                show(second);
            }
        } else if (state == QLatin1String("idle")) {
            // Refused, given up or disconnected: one radio again.
            QTimer::singleShot(0, this, [this, second] {
                if (m_second.get() == second && second->connectionState() == QLatin1String("idle")) {
                    if (!second->lastError().isEmpty()) {
                        m_first->noteFromOther(second->lastError());
                    }
                    close();
                }
            });
        }
    });
    qCInfo(lcMobile) << "two radios: the second page made in" << clock.elapsed() << "ms";
    second->connectAsSecond(name, address);
    if (second->connectionState() == QLatin1String("idle")) {
        m_first->noteFromOther(second->lastError());
        QTimer::singleShot(0, this, &TwoRadios::close);
    }
}

void TwoRadios::close()
{
    if (!m_second) {
        return;
    }
    qCInfo(lcMobile) << "two radios: one radio again";
    if (m_shown == m_second.get()) {
        show(m_first);
    }
    disconnect(m_second.get(), nullptr, this, nullptr);
    m_first->setPeer(nullptr);
    m_first->setOutOfView(false);
    // The displays and the page before the engine they read.
    delete m_firstDisplay.data();
    delete m_secondDisplay.data();
    delete m_secondPage.data();
    if (m_second->connectionState() != QLatin1String("idle")) {
        m_second->disconnectRadio(QStringLiteral("the second radio closed"));
    }
    m_secondQml.reset();
    m_second.reset();
    m_shown = m_first;
}

void TwoRadios::followRoom()
{
    if (!m_secondPage || !m_firstPage) {
        return;
    }
    m_secondPage->setPosition(m_firstPage->position());
    m_secondPage->setSize(m_firstPage->size());
    const QQuickItem* parent = pagesParent();
    m_secondPage->setProperty("keyboardLift", parent ? std::max(0.0, parent->height() - m_firstPage->height()) : 0.0);
}

// The first radio's Disconnect ends both. Its link gone by itself leaves the
// second one on the screen; the first tries again behind it.
void TwoRadios::followFirst()
{
    if (!m_second || m_first->connectionState() == QLatin1String("connected")) {
        return;
    }
    if (m_first->connectionState() == QLatin1String("idle") && m_first->disconnectAsked()) {
        close();
    } else if (m_second->connectionState() == QLatin1String("connected") && m_shown != m_second.get()) {
        show(m_second.get());
    }
}

void TwoRadios::show(MobileEngine* engine)
{
    if (!m_secondPage || !m_firstPage) {
        return;
    }
    const bool second = engine == m_second.get();
    if (m_shown != engine) {
        engine->refreshAll();   // what the other page changed in the settings
    }
    m_shown = engine;
    m_firstPage->setVisible(!second);
    m_secondPage->setVisible(second);
    QQuickItem* page = second ? m_secondPage : m_firstPage;
    page->forceActiveFocus();
    qCInfo(lcMobile) << "two radios: the" << (second ? "second" : "first") << "one's page";
    followView();
}

// SLOT is an item of the other radio's page: ENGINE's display goes there. A
// page that has no room for it (a phone) gives none.
void TwoRadios::place(MobileEngine* engine, QQuickItem* slot)
{
    const bool second = engine == m_second.get();
    QPointer<QQuickItem>& display = second ? m_secondDisplay : m_firstDisplay;
    if (!slot) {
        delete display.data();
        followView();
        return;
    }
    if (display && display->parentItem() != slot) {
        delete display.data();
    }
    if (!display) {
        QQmlEngine* qml = second ? static_cast<QQmlEngine*>(m_secondQml.get()) : m_firstQml;
        QQmlComponent component(qml);
        component.loadFromModule("AetherMobile", "RadioDisplay");
        display = qobject_cast<QQuickItem*>(component.create());
        if (!display) {
            qCWarning(lcMobile).noquote() << "two radios: the display was not made:" << component.errorString();
            return;
        }
        display->setParent(qml);
    }
    QQuickItem* item = display;
    item->setParentItem(slot);
    const auto fit = [item, slot] { item->setSize(QSizeF(slot->width(), slot->height())); };
    fit();
    connect(slot, &QQuickItem::widthChanged, item, fit);
    connect(slot, &QQuickItem::heightChanged, item, fit);
    followView();
}

// The radio neither of whose page nor display is in view gets a slow display.
void TwoRadios::followView()
{
    if (!m_second) {
        return;
    }
    const bool secondPage = m_shown == m_second.get();
    m_first->setOutOfView(secondPage && !m_firstDisplay);
    m_second->setOutOfView(!secondPage && !m_secondDisplay);
}

} // namespace AetherSDR::mobile
