#include "../include/usermanager.h"
#include <QSqlQuery>
#include <QSqlError>
#include <QCryptographicHash>
#include <QDateTime>
#include <QDebug>

UserManager::UserManager(DatabaseManager *dbManager, QObject *parent)
    : QObject(parent), m_dbManager(dbManager)
{
}

UserManager::~UserManager()
{
}

bool UserManager::authenticate(const QString &username, const QString &password)
{
    if (!m_dbManager || !m_dbManager->isDatabaseOpen()) {
        qWarning() << "Database not connected";
        return false;
    }

    QSqlQuery query;
    query.prepare("SELECT password_hash FROM users WHERE username = :username");
    query.bindValue(":username", username);

    if (query.exec() && query.next()) {
        QString storedHash = query.value(0).toString();
        return verifyPasswordHash(password, storedHash);
    }

    return false;
}

bool UserManager::addUser(const User &user)
{
    if (!m_dbManager || !m_dbManager->isDatabaseOpen()) {
        qWarning() << "Database not connected";
        return false;
    }

    // 检查用户名和邮箱是否已存在
    if (isUsernameExists(user.username)) {
        qWarning() << "Username already exists:" << user.username;
        return false;
    }

    if (isEmailExists(user.email)) {
        qWarning() << "Email already exists:" << user.email;
        return false;
    }

    QSqlQuery query;
    query.prepare(
        "INSERT INTO users (username, password_hash, email, is_admin, created_at, updated_at) "
        "VALUES (:username, :passwordHash, :email, :isAdmin, :createdAt, :updatedAt)"
    );
    query.bindValue(":username", user.username);
    query.bindValue(":passwordHash", generatePasswordHash(user.passwordHash)); // 假设传入的是原始密码
    query.bindValue(":email", user.email);
    query.bindValue(":isAdmin", user.isAdmin);
    query.bindValue(":createdAt", QDateTime::currentDateTime());
    query.bindValue(":updatedAt", QDateTime::currentDateTime());

    if (!query.exec()) {
        qWarning() << "Failed to add user:" << query.lastError().text();
        return false;
    }

    return true;
}

bool UserManager::updateUser(const User &user)
{
    if (!m_dbManager || !m_dbManager->isDatabaseOpen()) {
        qWarning() << "Database not connected";
        return false;
    }

    // 检查用户是否存在
    User existingUser = getUserById(user.id);
    if (existingUser.id == 0) {
        qWarning() << "User not found:" << user.id;
        return false;
    }

    // 检查用户名是否已被其他用户使用
    if (existingUser.username != user.username && isUsernameExists(user.username)) {
        qWarning() << "Username already exists:" << user.username;
        return false;
    }

    // 检查邮箱是否已被其他用户使用
    if (existingUser.email != user.email && isEmailExists(user.email)) {
        qWarning() << "Email already exists:" << user.email;
        return false;
    }

    QSqlQuery query;
    query.prepare(
        "UPDATE users SET username = :username, email = :email, is_admin = :isAdmin, updated_at = :updatedAt "
        "WHERE id = :id"
    );
    query.bindValue(":username", user.username);
    query.bindValue(":email", user.email);
    query.bindValue(":isAdmin", user.isAdmin);
    query.bindValue(":updatedAt", QDateTime::currentDateTime());
    query.bindValue(":id", user.id);

    // 如果密码已更改，则更新密码
    if (!user.passwordHash.isEmpty() && user.passwordHash != existingUser.passwordHash) {
        query.prepare(
            "UPDATE users SET username = :username, password_hash = :passwordHash, email = :email, is_admin = :isAdmin, updated_at = :updatedAt "
            "WHERE id = :id"
        );
        query.bindValue(":passwordHash", generatePasswordHash(user.passwordHash));
    }

    if (!query.exec()) {
        qWarning() << "Failed to update user:" << query.lastError().text();
        return false;
    }

    return true;
}

bool UserManager::deleteUser(int userId)
{
    if (!m_dbManager || !m_dbManager->isDatabaseOpen()) {
        qWarning() << "Database not connected";
        return false;
    }

    // 检查用户是否存在
    User user = getUserById(userId);
    if (user.id == 0) {
        qWarning() << "User not found:" << userId;
        return false;
    }

    QSqlQuery query;
    query.prepare("DELETE FROM users WHERE id = :id");
    query.bindValue(":id", userId);

    if (!query.exec()) {
        qWarning() << "Failed to delete user:" << query.lastError().text();
        return false;
    }

    return true;
}

QList<User> UserManager::getAllUsers()
{
    QList<User> users;

    if (!m_dbManager || !m_dbManager->isDatabaseOpen()) {
        qWarning() << "Database not connected";
        return users;
    }

    QSqlQuery query("SELECT * FROM users ORDER BY username ASC");
    while (query.next()) {
        User user;
        user.id = query.value("id").toInt();
        user.username = query.value("username").toString();
        user.passwordHash = query.value("password_hash").toString();
        user.email = query.value("email").toString();
        user.isAdmin = query.value("is_admin").toBool();
        user.createdAt = query.value("created_at").toDateTime();
        user.updatedAt = query.value("updated_at").toDateTime();

        users.append(user);
    }

    return users;
}

User UserManager::getUserByUsername(const QString &username)
{
    User user;

    if (!m_dbManager || !m_dbManager->isDatabaseOpen()) {
        qWarning() << "Database not connected";
        return user;
    }

    QSqlQuery query;
    query.prepare("SELECT * FROM users WHERE username = :username");
    query.bindValue(":username", username);

    if (query.exec() && query.next()) {
        user.id = query.value("id").toInt();
        user.username = query.value("username").toString();
        user.passwordHash = query.value("password_hash").toString();
        user.email = query.value("email").toString();
        user.isAdmin = query.value("is_admin").toBool();
        user.createdAt = query.value("created_at").toDateTime();
        user.updatedAt = query.value("updated_at").toDateTime();
    }

    return user;
}

User UserManager::getUserById(int userId)
{
    User user;

    if (!m_dbManager || !m_dbManager->isDatabaseOpen()) {
        qWarning() << "Database not connected";
        return user;
    }

    QSqlQuery query;
    query.prepare("SELECT * FROM users WHERE id = :id");
    query.bindValue(":id", userId);

    if (query.exec() && query.next()) {
        user.id = query.value("id").toInt();
        user.username = query.value("username").toString();
        user.passwordHash = query.value("password_hash").toString();
        user.email = query.value("email").toString();
        user.isAdmin = query.value("is_admin").toBool();
        user.createdAt = query.value("created_at").toDateTime();
        user.updatedAt = query.value("updated_at").toDateTime();
    }

    return user;
}

bool UserManager::changePassword(int userId, const QString &oldPassword, const QString &newPassword)
{
    if (!m_dbManager || !m_dbManager->isDatabaseOpen()) {
        qWarning() << "Database not connected";
        return false;
    }

    // 获取用户信息
    User user = getUserById(userId);
    if (user.id == 0) {
        qWarning() << "User not found:" << userId;
        return false;
    }

    // 验证旧密码
    if (!verifyPasswordHash(oldPassword, user.passwordHash)) {
        qWarning() << "Old password is incorrect";
        return false;
    }

    // 更新密码
    QSqlQuery query;
    query.prepare("UPDATE users SET password_hash = :passwordHash, updated_at = :updatedAt WHERE id = :id");
    query.bindValue(":passwordHash", generatePasswordHash(newPassword));
    query.bindValue(":updatedAt", QDateTime::currentDateTime());
    query.bindValue(":id", userId);

    if (!query.exec()) {
        qWarning() << "Failed to change password:" << query.lastError().text();
        return false;
    }

    return true;
}

bool UserManager::isUsernameExists(const QString &username)
{
    if (!m_dbManager || !m_dbManager->isDatabaseOpen()) {
        qWarning() << "Database not connected";
        return false;
    }

    QSqlQuery query;
    query.prepare("SELECT COUNT(*) FROM users WHERE username = :username");
    query.bindValue(":username", username);

    if (query.exec() && query.next()) {
        return query.value(0).toInt() > 0;
    }

    return false;
}

bool UserManager::isEmailExists(const QString &email)
{
    if (!m_dbManager || !m_dbManager->isDatabaseOpen()) {
        qWarning() << "Database not connected";
        return false;
    }

    QSqlQuery query;
    query.prepare("SELECT COUNT(*) FROM users WHERE email = :email");
    query.bindValue(":email", email);

    if (query.exec() && query.next()) {
        return query.value(0).toInt() > 0;
    }

    return false;
}

QString UserManager::generatePasswordHash(const QString &password)
{
    // 使用SHA256生成密码哈希
    QByteArray hash = QCryptographicHash::hash(password.toUtf8(), QCryptographicHash::Sha256);
    return hash.toHex();
}

bool UserManager::verifyPasswordHash(const QString &password, const QString &hash)
{
    // 验证密码哈希
    QByteArray computedHash = QCryptographicHash::hash(password.toUtf8(), QCryptographicHash::Sha256);
    return computedHash.toHex() == hash;
}