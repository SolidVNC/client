// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
//
// Single sign-on, and the questions of a SolidVNC server.
#include <doctest/doctest.h>

#include <array>
#include <memory>
#include <string>
#include <string_view>

#include "solidvnc/base/error.h"
#include "solidvnc/base/tcp_stream.h"
#include "solidvnc_server.h"
#include "test_viewer.h"
#include "viewer/single_sign_on.h"

using namespace solidvnc;
using namespace solidvnc::viewer;
using solidvnc::test::SignInRules;
using solidvnc::test::SolidVncServer;
using solidvnc::test::TestViewer;

namespace {

const TokenMethod kKerberos{TokenType::Kerberos, {}, {}, {}};
const TokenMethod kService{TokenType::OpenIdConnect, "https://id.test/realm", "solidvnc", "openid"};

/**
 * Get the bytes of a text.
 * @param text  The text.
 */
std::vector<std::uint8_t> bytesOf(std::string_view text) { return {text.begin(), text.end()}; }

/**
 * Get the token of a client as text.
 * @param attempt  The sign-in.
 */
std::string tokenOf(const rfb::SignInAttempt& attempt) {
    return {attempt.token().begin(), attempt.token().end()};
}

/** A computer with a Kerberos ticket, and an account service in memory. */
class TestSignOn final : public SingleSignOn, private sso::HttpClient {
public:
    std::shared_ptr<TokenExchange> kerberosTokens(const std::string& host, const SignInBinding&) override {
        ticketHost = host;
        return hasTicket ? std::make_shared<SingleToken>(TokenType::Kerberos, bytesOf("a ticket")) : nullptr;
    }
    sso::HttpClient* http() override { return hasHttp ? this : nullptr; }

    bool hasTicket = false;
    bool hasHttp = true;
    std::string ticketHost;

private:
    sso::HttpResponse send(const std::string& url, const std::string& form) override {
        if (url == "https://id.test/realm/.well-known/openid-configuration") {
            return {200, R"({"issuer": "https://id.test/realm", "token_endpoint": "https://id.test/token",
                             "authorization_endpoint": "https://id.test/auth?x=1"})"};
        }
        if (url == "https://id.test/token" && form.find("code=good") != std::string::npos) {
            return {200, R"({"id_token": "the token"})"};
        }
        return {404, ""};
    }
};

/**
 * Get a value from a web address.
 * @param address  The address.
 * @param name     The name.
 */
std::string valueOf(const std::string& address, const std::string& name) {
    const std::size_t start = address.find("&" + name + "=");
    REQUIRE(start != std::string::npos);
    const std::size_t value = start + name.size() + 2;
    return address.substr(value, address.find('&', value) - value);
}

/**
 * Complete the sign-in as a web browser does.
 * @param address  The address of the account service.
 * @param result   The result of the user, for example "code=good".
 */
void browse(const std::string& address, const std::string& result) {
    const std::string redirect = valueOf(address, "redirect_uri");  // "http%3A%2F%2Flocalhost%3A1234%2F"
    const std::string port = redirect.substr(redirect.find("localhost%3A") + 12);
    const auto stream = TcpStream::connect({"127.0.0.1", static_cast<std::uint16_t>(std::stoi(port))});
    stream->write(bytesOf("GET /?" + result + "&state=" + valueOf(address, "state") + " HTTP/1.1\r\n\r\n"));
    std::array<std::uint8_t, 1024> buffer;
    while (stream->readSome(buffer) > 0) {
    }
}

/** Accept the two tokens of TestSignOn. */
rfb::Decision acceptToken(const rfb::SignInAttempt& attempt) {
    const std::string token = tokenOf(attempt);
    return token == "the token" || token == "a ticket" ? rfb::Decision::accept() : rfb::Decision::refuse("No");
}

}  // namespace

TEST_CASE("The viewer uses the account of this computer") {
    SolidVncServer server({64, 48}, Feature::None, ".", {.decide = acceptToken, .password = true, .tokens = {kKerberos}});
    const auto signOn = std::make_shared<TestSignOn>();
    signOn->hasTicket = true;
    TestViewer viewer(SavedConnection{.address = server.address(), .options = {}}, {".", signOn, TestViewer::noPrinter});
    viewer.accept();
    viewer.next<event::Connected>();
    CHECK(signOn->ticketHost == "127.0.0.1");
}

TEST_CASE("The viewer asks for a password if it cannot use the account of this computer") {
    const auto decide = [](const rfb::SignInAttempt& attempt) {
        return attempt.matches("secret") ? rfb::Decision::accept() : rfb::Decision::refuse("No permission");
    };
    const auto signOn = std::make_shared<TestSignOn>();
    SavedConnection target;
    SignInRules rules{.decide = decide, .password = true, .tokens = {kKerberos}};
    SUBCASE("There is no ticket") {}
    SUBCASE("The user does not want it") {
        signOn->hasTicket = true;
        target.options.singleSignOn = false;
    }
    SUBCASE("The server refuses it") {
        signOn->hasTicket = true;
        rules.connections = 2;
    }
    SolidVncServer server({64, 48}, Feature::None, ".", rules);
    target.address = server.address();
    TestViewer viewer(target, {".", signOn, TestViewer::noPrinter});
    viewer.accept();
    const CredentialRequest request = viewer.next<event::CredentialsNeeded>().request;
    CHECK(request.acceptsPassword);
    CHECK(request.tokens.empty());
    viewer.connection.answerCredentials(Credentials{"sam", "secret"});
    viewer.next<event::Connected>();
}

TEST_CASE("The user can sign in on the web page of an account service") {
    SolidVncServer server({64, 48}, Feature::None, ".", {.decide = acceptToken, .tokens = {kKerberos, kService}});
    TestViewer viewer(SavedConnection{.address = server.address(), .options = {}}, {".", std::make_shared<TestSignOn>(), TestViewer::noPrinter});
    viewer.accept();
    const CredentialRequest request = viewer.next<event::CredentialsNeeded>().request;
    CHECK_FALSE(request.acceptsPassword);
    REQUIRE(request.tokens == std::vector{kService});
    viewer.connection.signInWith(request.tokens.front());
    const auto browser = viewer.next<event::BrowserNeeded>();
    CHECK(browser.service == "id.test");
    CHECK(browser.address.starts_with("https://id.test/auth?"));
    SUBCASE("The service accepts the user") {
        browse(browser.address, "code=good");
        viewer.next<event::BrowserDone>();
        viewer.next<event::Connected>();
    }
    SUBCASE("The service refuses the user") {
        browse(browser.address, "error=access_denied");
        const SessionResult result = viewer.next<event::Ended>().result;
        CHECK(result.reason == EndReason::AuthenticationFailed);
        CHECK(result.message.find("access_denied") != std::string::npos);
    }
    SUBCASE("The user stops") {
        viewer.connection.stop();
        CHECK(viewer.next<event::Ended>().result.reason == EndReason::Stopped);
    }
    SUBCASE("The window closes") {}  // The destructor must not wait for the browser.
}

TEST_CASE("The viewer tells if it has no possible method") {
    const auto signOn = std::make_shared<TestSignOn>();
    std::vector<TokenMethod> tokens{kKerberos, kService};
    SUBCASE("No web requests") { signOn->hasHttp = false; }
    SUBCASE("The service has no clear name") { tokens[1].issuer = "https://id.test@other.test"; }
    SolidVncServer server({64, 48}, Feature::None, ".", {.decide = acceptToken, .tokens = tokens});
    TestViewer viewer(SavedConnection{.address = server.address(), .options = {}}, {".", signOn, TestViewer::noPrinter});
    viewer.accept();
    const SessionResult result = viewer.next<event::Ended>().result;
    CHECK(result.reason == EndReason::AuthenticationFailed);
    CHECK(result.message.find("accepts no password") != std::string::npos);
}

TEST_CASE("The viewer answers the questions of the server") {
    const SignInQuestions questions{"A code is on your telephone.", {{"Code", true}, {"Reason", false}}};
    const auto decide = [&](const rfb::SignInAttempt& attempt) {
        const auto answers = attempt.ask(questions);
        const bool good = answers == std::vector<std::string>{"123456", "Repair"};
        if (good) attempt.ask({"Welcome", {}});
        return good ? rfb::Decision::accept() : rfb::Decision::refuse("The code is not correct.");
    };
    SolidVncServer server({64, 48}, Feature::None, ".", {.decide = decide, .password = true});
    TestViewer viewer(server.address());
    viewer.accept();
    viewer.next<event::CredentialsNeeded>();
    viewer.connection.answerCredentials(Credentials{"sam", "secret"});
    CHECK(viewer.next<event::QuestionsNeeded>().request == questions);
    SUBCASE("Correct answers") {
        viewer.connection.answerQuestions(std::vector<std::string>{"123456", "Repair"});
        CHECK(viewer.next<event::QuestionsNeeded>().request == SignInQuestions{"Welcome", {}});
        viewer.connection.answerQuestions(std::vector<std::string>{});
        viewer.next<event::Connected>();
    }
    SUBCASE("Wrong answers") {
        viewer.connection.answerQuestions(std::vector<std::string>{"1", ""});
        CHECK(viewer.next<event::Ended>().result.message.find("The code is not correct.") != std::string::npos);
    }
    SUBCASE("The user stops") {
        viewer.connection.answerQuestions(std::nullopt);
        viewer.next<event::Ended>();
    }
}

TEST_CASE("The name of an account service") {
    CHECK(serviceName("https://accounts.google.com") == "accounts.google.com");
    CHECK(serviceName("https://id.test:8443/realm/one") == "id.test:8443");
    for (const char* bad : {"http://id.test", "https://", "https://id.test@other.test/", "https://id.test?x",
                            "https://id.test\\other", "https://b\xC3\xA4nk.test"}) {
        CHECK(serviceName(bad).empty());
    }
}
