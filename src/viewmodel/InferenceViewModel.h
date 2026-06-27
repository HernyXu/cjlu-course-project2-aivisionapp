#pragma once
#include <QObject>
class InferenceViewModel : public QObject {
public:
    explicit InferenceViewModel(QObject *parent = nullptr) : QObject(parent) {}
};
