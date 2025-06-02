#pragma once
#include <string>
#include <vector>

const unsigned int MAX_USERNAME_LENGTH = 16;
const unsigned int MAX_PASSWORD_LENGTH = 16;

enum ROLE {
    USER = 0,
    BETA = 1,
    MODERATOR = 2,
    ADMIN = 3
};

struct software_info {
    int id;
    std::string name;
    std::string dll_name;
    std::string time_left;
};

class user {
private:
    std::string username;
    std::string password;
    ROLE role;

public:
    unsigned int current_step;
    std::vector<software_info> software;

    user(const std::string& _username, const std::string& _password)
        : username(_username), password(_password) {
        current_step = 0;
    }

    user() {
        current_step = 0;
    }

    std::string get_username() const {
        return username;
    }

    void set_username(const std::string& _username) {
        username = _username;
    }

    std::string get_password() const {
        return password;
    }

    void set_password(const std::string& pass_word) {
        password = pass_word;
    }

    void set_role(const ROLE role) {
        this->role = role;
    }

    ROLE get_role() {
        return this->role;
    }
};
