#pragma once

#include <QObject>
#include <QPointer>
#include <QTimer>

#include <functional>
#include <memory>

class QQmlApplicationEngine;
class QQmlEngine;
class QQuickItem;

namespace AetherSDR::mobile {

class MobileEngine;

// Two radios in one window (roadmap 413 a). Every page and control of the app
// reads its radio through the QML singleton Engine, one for each QML engine:
// so the second radio gets a MobileEngine and a QML engine of its own, and its
// page (SecondRadio.qml) lies in the first one's window. One page shows at a
// time; on a large screen it holds the other radio's display too.
class TwoRadios : public QObject {
    Q_OBJECT

public:
    // PREPARE gives a QML engine what the app's pages need beside Engine.
    TwoRadios(MobileEngine* first, QQmlApplicationEngine* qml, std::function<void(QQmlEngine*, MobileEngine*)> prepare,
              QObject* parent = nullptr);
    ~TwoRadios() override;

private:
    void open(const QString& name, const QString& address);
    void close();
    void show(MobileEngine* engine);
    void place(MobileEngine* engine, QQuickItem* slot);
    void watch(MobileEngine* engine);
    void followView();
    void followRoom();
    void followFirst();
    QQuickItem* pagesParent() const;

    MobileEngine* m_first;
    QQmlApplicationEngine* m_firstQml;
    std::function<void(QQmlEngine*, MobileEngine*)> m_prepare;
    std::unique_ptr<MobileEngine> m_second;
    std::unique_ptr<QQmlApplicationEngine> m_secondQml;
    QPointer<QQuickItem> m_firstPage;
    QPointer<QQuickItem> m_secondPage;
    // Each radio's display made for the other one's page.
    QPointer<QQuickItem> m_firstDisplay;
    QPointer<QQuickItem> m_secondDisplay;
    QPointer<MobileEngine> m_shown;
    bool m_wasConnected{false};
};

} // namespace AetherSDR::mobile
