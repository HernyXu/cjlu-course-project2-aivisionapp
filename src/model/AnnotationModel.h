#pragma once
#include <QObject>
#include <QStringList>

class AnnotationModel : public QObject {
public:
    explicit AnnotationModel(QObject *parent = nullptr) : QObject(parent) {}
    QStringList defaultClasses() const { return {"license_plate","vehicle"}; }
};
