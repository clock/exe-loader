#include <string>

class user {
private:
    std::string username;
    std::string password;

public:
    const unsigned int MAX_USERNAME_LENGTH = 16;
    const unsigned int MAX_PASSWORD_LENGTH = 16;

    user(const std::string& _username, const std::string& _password)
        : username(_username), password(_password) {}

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
};
