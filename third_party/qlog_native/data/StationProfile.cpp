#include "data/StationProfile.h"
#include "data/StationRuntimeProvider.h"
#include "data/Gridsquare.h"
#include "data/Data.h"
#include "core/debug.h"

#include <QVariant>
#include <QSqlQuery>
#include <QSqlError>

MODULE_IDENTIFICATION("qlog.data.stationprofile");

QDataStream& operator<<(QDataStream& out, const StationProfile& v)
{
    out << v.profileName << v.callsign << v.locator
        << v.operatorName << v.operatorCallsign << v.qthName << v.iota
        << v.sota << v.sig << v.sigInfo << v.vucc
        << v.wwff << v.pota << v.ituz << v.cqz << v.dxcc << v.country << v.county << v.darcDOK;
    return out;
}

QDataStream& operator>>(QDataStream& in, StationProfile& v)
{
    in >> v.profileName;
    in >> v.callsign;
    in >> v.locator;
    in >> v.operatorName;
    in >> v.operatorCallsign;
    in >> v.qthName;
    in >> v.iota;
    in >> v.sota;
    in >> v.sig;
    in >> v.sigInfo;
    in >> v.vucc;
    in >> v.wwff;
    in >> v.pota;
    in >> v.ituz;
    in >> v.cqz;
    in >> v.dxcc;
    in >> v.country;
    in >> v.county;
    in >> v.darcDOK;

    return in;
}

StationProfilesManager::StationProfilesManager() :
    ProfileManagerSQL<StationProfile>("station_profiles")
{
    FCT_IDENTIFICATION;

    QSqlQuery profileQuery;

    if ( ! profileQuery.prepare("SELECT profile_name, callsign, locator, "
                                "operator_name, qth_name, iota, sota, sig, sig_info, vucc, pota, "
                                "ituz, cqz, dxcc, country, county, operator_callsign, darc_dok, wwff "
                                "FROM station_profiles") )
    {
        qWarning()<< "Cannot prepare select";
    }

    if ( profileQuery.exec() )
    {
        while (profileQuery.next())
        {
            StationProfile profileDB;
            profileDB.profileName = profileQuery.value(0).toString();
            profileDB.callsign =  profileQuery.value(1).toString();
            profileDB.locator =  profileQuery.value(2).toString();
            profileDB.operatorName =  profileQuery.value(3).toString();
            profileDB.qthName =  profileQuery.value(4).toString();
            profileDB.iota =  profileQuery.value(5).toString();
            profileDB.sota =  profileQuery.value(6).toString();
            profileDB.sig =  profileQuery.value(7).toString();
            profileDB.sigInfo =  profileQuery.value(8).toString();
            profileDB.vucc =  profileQuery.value(9).toString();
            profileDB.pota = profileQuery.value(10).toString();
            profileDB.ituz = profileQuery.value(11).toInt();
            profileDB.cqz = profileQuery.value(12).toInt();
            profileDB.dxcc = profileQuery.value(13).toInt();
            profileDB.country = profileQuery.value(14).toString();
            profileDB.county = profileQuery.value(15).toString();
            profileDB.operatorCallsign = profileQuery.value(16).toString();
            profileDB.darcDOK = profileQuery.value(17).toString();
            profileDB.wwff = profileQuery.value(18).toString();

            addProfile(profileDB.profileName, profileDB);
        }
    }
    else
    {
        qInfo() << "Station Profile DB select error " << profileQuery.lastError().text();
    }

    statusProvider = createStationRuntimeProvider(this);
}

RuntimeProvider *StationProfilesManager::getRuntimeProvider() const
{
    FCT_IDENTIFICATION;
    return statusProvider;
}

bool StationProfilesManager::selectMadModemStation(const QString &call, const QString &grid,
                                                 const QString &name, const QString &qth, QString &error)
{
    StationProfile station;
    if (!call.isEmpty()) {
        auto names = profileNameList();
        const auto active = getCurProfile1().profileName;
        if (names.removeOne(active)) names.prepend(active);
        for (const auto &key : names) {
            const auto prior = getProfile(key);
            if (prior.callsign.compare(call, Qt::CaseInsensitive) == 0 &&
                prior.locator.compare(grid, Qt::CaseInsensitive) == 0) {
                station = prior;
                break;
            }
        }
        if (station.profileName.isEmpty()) {
            const auto base = grid.isEmpty() ? call : call + QStringLiteral(" / ") + grid;
            station.profileName = base;
            for (int i = 2; names.contains(station.profileName); ++i)
                station.profileName = QStringLiteral("%1 (%2)").arg(base).arg(i);
        }
        station.callsign = call;
        station.locator = grid;
        station.operatorName = name;
        station.operatorCallsign = call;
        station.qthName = qth;
        if (!station.dxcc) {
            const auto entity = Data::instance()->lookupDxcc(call);
            if (entity.dxcc) {
                station.dxcc = entity.dxcc;
                station.country = entity.country;
                station.cqz = entity.cqz;
                station.ituz = entity.ituz;
            }
        }
    }
    return station == getCurProfile1() || storeSelected(station, error);
}

bool StationProfilesManager::storeSelected(const StationProfile &station, QString &error)
{
    auto db = QSqlDatabase::database();
    if (!db.transaction()) {
        error = db.lastError().text();
        return false;
    }
    QSqlQuery query(db);
    bool ok = query.exec(QStringLiteral("UPDATE station_profiles SET selected=NULL WHERE selected=1"));
    if (ok && !station.profileName.isEmpty()) {
        const QVariantMap values{
            {"callsign", station.callsign}, {"locator", station.locator.isEmpty() ? QStringLiteral("") : station.locator},
            {"operator_name", station.operatorName}, {"operator_callsign", station.operatorCallsign},
            {"qth_name", station.qthName}, {"iota", station.iota}, {"sota", station.sota},
            {"sig", station.sig}, {"sig_info", station.sigInfo}, {"vucc", station.vucc},
            {"wwff", station.wwff}, {"pota", station.pota}, {"ituz", station.ituz},
            {"cqz", station.cqz}, {"dxcc", station.dxcc}, {"country", station.country},
            {"county", station.county}, {"darc_dok", station.darcDOK}, {"selected", 1}
        };
        QStringList assignments, placeholders;
        const QStringList keys = values.keys();
        for (const auto &key : keys) {
            assignments << key + "=excluded." + key;
            placeholders << "?";
        }
        ok = query.prepare(QStringLiteral("INSERT INTO station_profiles(profile_name,%1) VALUES (?,%2) "
                                          "ON CONFLICT(profile_name) DO UPDATE SET %3")
                           .arg(keys.join(','), placeholders.join(','), assignments.join(',')));
        query.addBindValue(station.profileName);
        for (const auto &value : values) query.addBindValue(value);
        ok = ok && query.exec();
    }
    if (!ok || !db.commit()) {
        error = ok ? db.lastError().text() : query.lastError().text();
        db.rollback();
        return false;
    }
    if (!station.profileName.isEmpty()) addProfile(station.profileName, station);
    publishSelection(station.profileName);
    return true;
}

StationProfile StationProfilesManager::findByCallsign(const QString &callsign)
{
    FCT_IDENTIFICATION;
    qCDebug(function_parameters) << callsign;

    const auto active = getCurProfile1();
    if (!active.callsign.isEmpty() && active.callsign.compare(callsign, Qt::CaseInsensitive) == 0)
        return active;
    const QStringList &names = profileNameList();
    for ( const QString &name : names )
    {
        StationProfile profile = getProfile(name);
        if ( profile.callsign.compare(callsign, Qt::CaseInsensitive) == 0 )
            return profile;
    }

    return StationProfile();
}

QList<StationProfile> StationProfilesManager::findMatchingProfiles(const QString &callsign,
                                                                   const QString &locator)
{
    FCT_IDENTIFICATION;
    qCDebug(function_parameters) << callsign << locator;

    const QString stationCallsign = callsign.trimmed();
    const Gridsquare stationLocation(locator.trimmed());
    QList<StationProfile> matches;

    if ( stationCallsign.isEmpty() || !stationLocation.isValid() )
        return matches;

    const QStringList names = profileNameList();

    for ( const QString &name : names )
    {
        const StationProfile profile = getProfile(name);

        if ( profile.callsign.trimmed().compare(stationCallsign, Qt::CaseInsensitive) != 0 )
            continue;

        if ( profile.locator == stationLocation.getGrid() )
            matches.append(profile);
    }

    return matches;
}

bool StationProfile::operator==(const StationProfile &profile)
{
    return (profile.profileName == this->profileName
            && profile.callsign == this->callsign
            && profile.locator == this->locator
            && profile.operatorName == this->operatorName
            && profile.qthName == this->qthName
            && profile.iota == this->iota
            && profile.sota == this->sota
            && profile.sig == this->sig
            && profile.sigInfo == this->sigInfo
            && profile.vucc == this->vucc
            && profile.wwff == this->wwff
            && profile.pota == this->pota
            && profile.ituz == this->ituz
            && profile.cqz == this->cqz
            && profile.dxcc == this->dxcc
            && profile.country == this->country
            && profile.county == this->county
            && profile.operatorCallsign == this->operatorCallsign
            && profile.darcDOK == this->darcDOK
            );
}

bool StationProfile::operator!=(const StationProfile &profile)
{
    return !operator==(profile);
}

QString StationProfile::toHTMLString() const
{
    QString ret = "<b>" + QObject::tr("Logging Station Callsign") + ":</b> " + callsign + "<br/>" +
                  ((!locator.isEmpty()) ? "<b>" + QObject::tr("My Gridsquare") + ":</b> " + locator + "<br/>" : "") +
                  ((!operatorName.isEmpty()) ? "<b>" + QObject::tr("Operator Name") + ":</b> " + operatorName + "<br/>" : "") +
                  ((!operatorCallsign.isEmpty()) ? "<b>" + QObject::tr("Operator Callsign") + ":</b> " + operatorCallsign + "<br/>" : "") +
                  ((!qthName.isEmpty()) ? "<b>" + QObject::tr("My City") + ":</b> " + qthName + "<br/>" : "") +
                  ((!country.isEmpty()) ? "<b>" + QObject::tr("My Country") + ":</b> " + country + "<br/>" : "") +
                  ((!county.isEmpty()) ? "<b>" + QObject::tr("My County") + ":</b> " + county + "<br/>" : "") +
                  ((!iota.isEmpty()) ? "<b>" + QObject::tr("My IOTA") + ":</b> " + iota + "<br/>" : "") +
                  ((!sota.isEmpty()) ? "<b>" + QObject::tr("My SOTA") + ":</b> " + sota + "<br/>" : "" ) +
                  ((!sig.isEmpty()) ? "<b>" + QObject::tr("My Special Interest Activity") + ":</b> " + sig + "<br/>" : "" )+
                  ((!sigInfo.isEmpty()) ? "<b>" + QObject::tr("My Spec. Interes Activity Info") + ":</b> " + sigInfo + "<br/>" : "" )+
                  ((!vucc.isEmpty()) ? "<b>" + QObject::tr("My VUCC Grids") + ":</b> " + vucc + "<br/>" : "") +
                  ((!wwff.isEmpty()) ? "<b>" + QObject::tr("My WWFF") + ":</b> " + wwff + "<br/>" : "") +
                  ((!pota.isEmpty()) ? "<b>" + QObject::tr("My POTA Ref") + ":</b> " + pota : "") +
                  ((!pota.isEmpty()) ? "<b>" + QObject::tr("My DARC DOK") + ":</b> " + darcDOK : "") +
                  ((ituz != 0) ? "<b>" + QObject::tr("My ITU") + ":</b> " + QString::number(ituz) : "") + " " +
                  ((cqz != 0) ? "<b>" + QObject::tr("My CQZ") + ":</b> " + QString::number(cqz) : "") + " " +
                  ((dxcc != 0) ? "<b>" + QObject::tr("My DXCC") + ":</b> " + QString::number(dxcc) : "");
    return ret;
}

QString StationProfile::getContactInnerJoin() const
{
    FCT_IDENTIFICATION;

    QStringList ret({"contacts.station_callsign = station_profiles.callsign",
                     "contacts.my_gridsquare = station_profiles.locator"});

    auto addIfNoEmpty = [&](const QString &field, const QString& contact, const QString &profile)
    {
        if ( ! field.isEmpty() ) ret << "contacts." + contact + " = station_profiles." + profile;
    };

    auto addIfNoEmptyNumber = [&](int field, const QString& contact, const QString &profile)
    {
        if ( field ) ret << "contacts." + contact + " = station_profiles." + profile;
    };

    addIfNoEmpty(operatorName, "my_name_intl", "operator_name");
    addIfNoEmpty(qthName, "my_city_intl", "qth_name");
    addIfNoEmpty(iota, "my_iota", "iota");
    addIfNoEmpty(sota, "my_sota", "sota");
    addIfNoEmpty(sig, "my_sig_intl", "sig");
    addIfNoEmpty(sigInfo, "my_sig_info_intl", "sig_info");
    addIfNoEmpty(vucc, "my_vucc_grids", "vucc");
    addIfNoEmpty(wwff, "my_wwff_ref", "wwff");
    addIfNoEmpty(pota, "my_pota_ref", "pota");
    addIfNoEmptyNumber(ituz, "my_itu_zone", "ituz");
    addIfNoEmptyNumber(cqz, "my_cq_zone", "cqz");
    addIfNoEmptyNumber(dxcc, "my_dxcc", "dxcc");
    // skipping Country - depends on dxcc
    addIfNoEmpty(county, "my_cnty", "county");
    addIfNoEmpty(operatorCallsign, "operator", "operator_callsign");
    addIfNoEmpty(darcDOK, "my_darc_dok", "darc_dok");

    return "(" + ret.join(" AND ") + ")";
}
