#pragma once
#include <QObject>

class AnnotationViewModel : public QObject {
public:
    explicit AnnotationViewModel(QObject *parent = nullptr) : QObject(parent) {}
};
