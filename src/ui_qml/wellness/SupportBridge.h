// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVector>
#include <QtQml/qqmlregistration.h>

namespace moodboost::qml {

class MainBridge;

/// QML bridge for the Support & Crisis Resources dialog (SupportDialog.qml).
class SupportBridge : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Provided by MainBridge")

    Q_PROPERTY(QVariantList countries READ countries NOTIFY changed)
    Q_PROPERTY(QStringList countryChoices READ countryChoices NOTIFY changed)
    Q_PROPERTY(QString selectedCountry READ selectedCountry NOTIFY changed)
    Q_PROPERTY(int selectedIndex READ selectedIndex NOTIFY changed)
    Q_PROPERTY(QString emergencyText READ emergencyText NOTIFY changed)
    Q_PROPERTY(QVariantList services READ services NOTIFY changed)
    Q_PROPERTY(QString fallbackLabel READ fallbackLabel NOTIFY changed)
    Q_PROPERTY(QString fallbackUrl READ fallbackUrl NOTIFY changed)

public:
    explicit SupportBridge(MainBridge* app, QObject* parent = nullptr);

    QVariantList countries() const { return m_countriesVariant; }
    QStringList countryChoices() const { return m_countryChoices; }
    QString selectedCountry() const { return m_selectedCountry; }
    int selectedIndex() const { return m_selectedIndex; }
    QString emergencyText() const { return m_emergencyText; }
    QVariantList services() const { return m_services; }
    QString fallbackLabel() const { return m_fallbackLabel; }
    QString fallbackUrl() const { return m_fallbackUrl; }

    Q_INVOKABLE void refreshForCountry(const QString& code = QString());
    Q_INVOKABLE void openUrl(const QString& url);
    Q_INVOKABLE void clearForLock();

    /// ISO country code from the current system locale (empty if unknown).
    static QString systemHelplineCountryCode();

signals:
    void changed();

private:
    struct Service {
        QString name;
        QString phone;
        QString sms;
        QString hours;
        QString url;
    };

    struct Country {
        QString code;
        QString name;
        QString emergency;
        QVector<Service> services;
    };

    void loadHelplines();
    int indexOfCountry(const QString& code) const;
    void populateCountry(int index);

    MainBridge* m_app = nullptr;
    QVector<Country> m_countryData;
    QVariantList m_countriesVariant;
    QStringList m_countryChoices;

    QString m_selectedCountry;
    int m_selectedIndex = -1;
    QString m_emergencyText;
    QVariantList m_services;
    QString m_fallbackLabel;
    QString m_fallbackUrl;
};

} // namespace moodboost::qml
