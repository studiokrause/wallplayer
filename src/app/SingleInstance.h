#pragma once
#include <QLocalServer>
#include <QStringList>

// One running program per profile: a second start hands its files over and quits.
class SingleInstance : public QObject {
    Q_OBJECT
public:
    explicit SingleInstance(const QString& profile, QObject* parent = nullptr);
    ~SingleInstance() override;

    bool primary() const { return primary_; }
    bool send(const QStringList& files);  // to the running program; absolute paths

signals:
    void received(const QStringList& files);

private:
    void accept();

    QString name_;
    void* mutex_ = nullptr;
    bool primary_ = false;
    QLocalServer server_;
};
