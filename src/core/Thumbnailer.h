#pragma once
#include <QHash>
#include <QImage>
#include <QMutex>
#include <QStringList>
#include <QThread>
#include <QWaitCondition>

// Makes a small picture and reads the length of every listed file in the background.
// Uses its own libmpv instance with the software renderer, so it never touches the output.
class Thumbnailer : public QThread {
    Q_OBJECT
public:
    struct Item {
        QImage image;
        double seconds = 0;  // 0 for pictures
        bool failed = false;
    };

    explicit Thumbnailer(QObject* parent = nullptr);
    ~Thumbnailer() override;

    // Returns what is known and queues the file if it is not known yet.
    Item item(const QString& file);

signals:
    void done(const QString& file);

protected:
    void run() override;

private:
    QMutex mutex_;
    QWaitCondition condition_;
    QHash<QString, Item> items_;
    QStringList queue_;
    bool quit_ = false;
};
