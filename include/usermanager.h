#ifndef USERMANAGER_H
#define USERMANAGER_H

#include <QObject>
#include <QString>
#include <QList>
#include "databasemanager.h"

// 用户结构体
struct User {
    int id;
    QString username;
    QString passwordHash;
    QString email;
    bool isAdmin;
    QDateTime createdAt;
    QDateTime updatedAt;
};

class UserManager : public QObject
{
    Q_OBJECT

public:
    explicit UserManager(DatabaseManager *dbManager, QObject *parent = nullptr);
    ~UserManager();

    // 用户认证
    bool authenticate(const QString &username, const QString &password);

    // 添加用户
    bool addUser(const User &user);

    // 更新用户
    bool updateUser(const User &user);

    // 删除用户
    bool deleteUser(int userId);

    // 获取所有用户
    QList<User> getAllUsers();

    // 根据用户名获取用户
    User getUserByUsername(const QString &username);

    // 根据ID获取用户
    User getUserById(int userId);

    // 修改密码
    bool changePassword(int userId, const QString &oldPassword, const QString &newPassword);

    // 检查用户名是否已存在
    bool isUsernameExists(const QString &username);

    // 检查邮箱是否已存在
    bool isEmailExists(const QString &email);

private:
    DatabaseManager *m_dbManager;

    // 生成密码哈希
    QString generatePasswordHash(const QString &password);

    // 验证密码哈希
    bool verifyPasswordHash(const QString &password, const QString &hash);
};

#endif // USERMANAGER_H