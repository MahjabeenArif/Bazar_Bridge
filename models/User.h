#ifndef BAZAARBRIDGE_USER_H
#define BAZAARBRIDGE_USER_H

#include "../dsa/DoublyLinkedList.h"
#include "../dsa/DynamicArray.h"
#include <string>

namespace bb {
namespace models {

enum class UserRole {
    Buyer,
    Seller,
    Admin
};

inline std::string roleToString(UserRole r) {
    switch (r) {
        case UserRole::Buyer: return "buyer";
        case UserRole::Seller: return "seller";
        case UserRole::Admin: return "admin";
    }
    return "buyer";
}

inline UserRole stringToRole(const std::string& s) {
    if (s == "seller") return UserRole::Seller;
    if (s == "admin") return UserRole::Admin;
    return UserRole::Buyer;
}

/**
 * Base User OOP class. Buyer, Seller and Admin inherit shared identity,
 * credential verification and role-based permission checks.
 */
class User {
protected:
    std::string id_;
    std::string name_;
    std::string email_;
    std::string passwordHash_;
    std::string recoveryHint_;
    std::string recoveryAnswerHash_;
    UserRole role_;
    bool active_;
    std::string createdAt_;

public:
    User()
        : role_(UserRole::Buyer), active_(true) {}

    User(const std::string& id,
         const std::string& name,
         const std::string& email,
         const std::string& passwordHash,
         const std::string& recoveryHint,
         const std::string& recoveryAnswerHash,
         UserRole role,
         bool active,
         const std::string& createdAt)
        : id_(id),
          name_(name),
          email_(email),
          passwordHash_(passwordHash),
          recoveryHint_(recoveryHint),
          recoveryAnswerHash_(recoveryAnswerHash),
          role_(role),
          active_(active),
          createdAt_(createdAt) {}

    virtual ~User() {}

    virtual std::string roleLabel() const { return roleToString(role_); }

    virtual bool canBuy() const { return role_ == UserRole::Buyer; }
    virtual bool canSell() const { return role_ == UserRole::Seller; }
    virtual bool canModerate() const { return role_ == UserRole::Admin; }

    const std::string& id() const { return id_; }
    const std::string& name() const { return name_; }
    const std::string& email() const { return email_; }
    const std::string& passwordHash() const { return passwordHash_; }
    const std::string& recoveryHint() const { return recoveryHint_; }
    const std::string& recoveryAnswerHash() const { return recoveryAnswerHash_; }
    UserRole role() const { return role_; }
    bool isActive() const { return active_; }
    const std::string& createdAt() const { return createdAt_; }

    void setName(const std::string& n) { name_ = n; }
    void setPasswordHash(const std::string& h) { passwordHash_ = h; }
    void setActive(bool a) { active_ = a; }
};

class Buyer : public User {
private:
    dsa::DoublyLinkedList<std::string> recentlyViewedIds_;
    dsa::DynamicArray<std::string> blockedSellerIds_;
    int rewardPoints_;

public:
    Buyer() : User(), rewardPoints_(0) { role_ = UserRole::Buyer; }

    Buyer(const std::string& id,
          const std::string& name,
          const std::string& email,
          const std::string& passwordHash,
          const std::string& recoveryHint,
          const std::string& recoveryAnswerHash,
          bool active,
          const std::string& createdAt,
          int rewardPoints = 0)
        : User(id, name, email, passwordHash, recoveryHint, recoveryAnswerHash, UserRole::Buyer, active, createdAt),
          rewardPoints_(rewardPoints) {}

    void recordViewedProduct(const std::string& productId, int* stepsOut = nullptr) {
        recentlyViewedIds_.pushUniqueFront(productId, 8, stepsOut);
    }

    const dsa::DoublyLinkedList<std::string>& recentlyViewed() const { return recentlyViewedIds_; }
    dsa::DoublyLinkedList<std::string>& recentlyViewedMutable() { return recentlyViewedIds_; }

    void blockSeller(const std::string& sellerId) {
        for (int i = 0; i < blockedSellerIds_.size(); ++i) {
            if (blockedSellerIds_[i] == sellerId) return;
        }
        blockedSellerIds_.pushBack(sellerId);
    }

    bool hasBlockedSeller(const std::string& sellerId) const {
        for (int i = 0; i < blockedSellerIds_.size(); ++i) {
            if (blockedSellerIds_[i] == sellerId) return true;
        }
        return false;
    }

    const dsa::DynamicArray<std::string>& blockedSellers() const { return blockedSellerIds_; }

    int rewardPoints() const { return rewardPoints_; }
    void addRewardPoints(int pts) { rewardPoints_ += pts; }
};

class Seller : public User {
private:
    std::string shopId_;
    bool verified_;

public:
    Seller() : User(), verified_(true) { role_ = UserRole::Seller; }

    Seller(const std::string& id,
           const std::string& name,
           const std::string& email,
           const std::string& passwordHash,
           const std::string& recoveryHint,
           const std::string& recoveryAnswerHash,
           bool active,
           const std::string& createdAt,
           const std::string& shopId = "",
           bool verified = true)
        : User(id, name, email, passwordHash, recoveryHint, recoveryAnswerHash, UserRole::Seller, active, createdAt),
          shopId_(shopId),
          verified_(verified) {}

    const std::string& shopId() const { return shopId_; }
    void setShopId(const std::string& sid) { shopId_ = sid; }
    bool isVerified() const { return verified_; }
    void setVerified(bool v) { verified_ = v; }
};

class Admin : public User {
private:
    int clearanceLevel_;

public:
    Admin() : User(), clearanceLevel_(1) { role_ = UserRole::Admin; }

    Admin(const std::string& id,
          const std::string& name,
          const std::string& email,
          const std::string& passwordHash,
          const std::string& recoveryHint,
          const std::string& recoveryAnswerHash,
          bool active,
          const std::string& createdAt,
          int clearance = 1)
        : User(id, name, email, passwordHash, recoveryHint, recoveryAnswerHash, UserRole::Admin, active, createdAt),
          clearanceLevel_(clearance) {}

    int clearanceLevel() const { return clearanceLevel_; }
};

} // namespace models
} // namespace bb

#endif // BAZAARBRIDGE_USER_H
