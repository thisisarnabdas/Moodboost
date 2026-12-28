// SPDX-License-Identifier: GPL-3.0-or-later
#include "wellness/SupportBridge.h"
#include "core/MainBridge.h"

#include "repositories/SettingsRepository.h"

#include <QCoreApplication>
#include <QDesktopServices>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QUrl>
#include <QVariantMap>

namespace moodboost::qml {

SupportBridge::SupportBridge(MainBridge* app, QObject* parent)
    : QObject(parent)
    , m_app(app)
{
    loadHelplines();
}

void SupportBridge::loadHelplines()
{
    m_countryData.clear();
    m_countriesVariant.clear();
    m_countryChoices.clear();
    m_fallbackUrl = QStringLiteral("https://findahelpline.com/");
    m_fallbackLabel = QStringLiteral("Find A Helpline (Global Crisis Directory)");

    QFile file(QStringLiteral(":/content/helplines.json"));
    if (!file.open(QIODevice::ReadOnly)) {
        return;
    }
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    if (!doc.isObject()) {
        return;
    }

    const QJsonObject root = doc.object();
    m_fallbackUrl = root.value(QStringLiteral("fallback_url"))
                        .toString(QStringLiteral("https://findahelpline.com/"));
    m_fallbackLabel = root.value(QStringLiteral("fallback_label"))
                          .toString(QStringLiteral("Find A Helpline (Global Crisis Directory)"));

    const QJsonArray countriesArray = root.value(QStringLiteral("countries")).toArray();
    for (const QJsonValue& countryValue : countriesArray) {
        const QJsonObject countryObject = countryValue.toObject();
        Country country;
        country.code = countryObject.value(QStringLiteral("code")).toString();
        country.name = countryObject.value(QStringLiteral("name")).toString();
        country.emergency = countryObject.value(QStringLiteral("emergency")).toString();

        const QJsonArray servicesArray = countryObject.value(QStringLiteral("services")).toArray();
        for (const QJsonValue& serviceValue : servicesArray) {
            const QJsonObject serviceObject = serviceValue.toObject();
            Service service;
            service.name = serviceObject.value(QStringLiteral("name")).toString();
            service.phone = serviceObject.value(QStringLiteral("phone")).toString();
            service.sms = serviceObject.value(QStringLiteral("sms")).toString();
            service.hours = serviceObject.value(QStringLiteral("hours")).toString();
            service.url = serviceObject.value(QStringLiteral("url")).toString();
            country.services.append(service);
        }

        m_countryData.append(country);

        const QString label = QStringLiteral("%1 (%2)").arg(country.name, country.code);
        QVariantMap map;
        map.insert(QStringLiteral("code"), country.code);
        map.insert(QStringLiteral("name"), country.name);
        map.insert(QStringLiteral("label"), label);
        m_countriesVariant.append(map);
        m_countryChoices.append(label);
    }
}

int SupportBridge::indexOfCountry(const QString& code) const
{
    for (int i = 0; i < m_countryData.size(); ++i) {
        if (m_countryData.at(i).code.compare(code, Qt::CaseInsensitive) == 0) {
            return i;
        }
    }
    return -1;
}

void SupportBridge::populateCountry(int index)
{
    if (index < 0 || index >= m_countryData.size()) {
        return;
    }
    const Country& country = m_countryData.at(index);
    m_selectedIndex = index;
    m_selectedCountry = country.code;

    const bool international = (country.code.compare(QStringLiteral("INTL"), Qt::CaseInsensitive) == 0);
    if (country.emergency.isEmpty() || international) {
        m_emergencyText.clear();
    } else {
        m_emergencyText = QCoreApplication::translate("SupportWidget",
                                                      "Emergency Services (%1): Call %2")
                              .arg(country.name, country.emergency);
    }

    m_services.clear();
    m_services.reserve(country.services.size());
    for (const Service& service : country.services) {
        QVariantMap map;
        map.insert(QStringLiteral("name"), service.name);
        map.insert(QStringLiteral("phone"), service.phone);
        map.insert(QStringLiteral("sms"), service.sms);
        map.insert(QStringLiteral("hours"), service.hours);
        map.insert(QStringLiteral("url"), service.url);
        m_services.append(map);
    }
    emit changed();
}

void SupportBridge::refreshForCountry(const QString& code)
{
    QString target = code.trimmed().toUpper();
    if (target.isEmpty() && m_app) {
        if (auto* settingsRepo = m_app->settingsRepository()) {
            if (settingsRepo->helplineCountryExplicitlyChosen()) {
                target = settingsRepo->helplineCountry().trimmed().toUpper();
            }
        }
    }
    if (target.isEmpty()) {
        target = systemHelplineCountryCode();
    }

    int index = indexOfCountry(target);
    if (index < 0) {
        index = indexOfCountry(QStringLiteral("INTL"));
    }
    if (index < 0) {
        return;
    }
    populateCountry(index);
}

QString SupportBridge::systemHelplineCountryCode()
{
    const QLocale locale = QLocale::system();
    QString code = QLocale::territoryToString(locale.territory()).trimmed().toUpper();
    if (code.isEmpty()) {
        const QString name = locale.name();
        const int sep = name.indexOf(QLatin1Char('_'));
        if (sep >= 0) {
            code = name.mid(sep + 1).section(QLatin1Char('.'), 0, 0).trimmed().toUpper();
        }
    }
    return code;
}

void SupportBridge::openUrl(const QString& url)
{
    const QString trimmed = url.trimmed();
    if (trimmed.isEmpty()) {
        return;
    }
    QDesktopServices::openUrl(QUrl(trimmed));
}

void SupportBridge::clearForLock()
{
    m_selectedCountry.clear();
    m_selectedIndex = -1;
    m_emergencyText.clear();
    m_services.clear();
    emit changed();
}

} // namespace moodboost::qml
