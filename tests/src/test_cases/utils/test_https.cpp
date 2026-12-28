/*
 * test_https.cpp
 *
 * Fetching a file over HTTPS (src/utils/Https.h) only from a server that proves who it is, played by a local one.
 */

#include "test_utils/HttpsServer.h"
#include "test_utils/TestSuite.h"
#include "utils/Https.h"
#include "utils/utils.h"
#include <ctime>
#include <expected>
#include <gtest/gtest.h>
#include <string>

class TestHttps : public TestSuite
{
  protected:
	/** A server that has a file, and pages that redirect */
	TestHttps()
	{
		m_service.GET("/file", [](HttpRequest*, HttpResponse* response) { return response->String("contents"); });
		redirect("/moved", "/file");
		redirect("/loop", "/loop");
		m_service.GET("/plain",
					  [](HttpRequest*, HttpResponse* response)
					  { return response->Redirect("http://localhost:1/file", HTTP_STATUS_FOUND); });
	}

	/** Have the page `from` lead to `to`, on the same server, which is `m_server` once a test sets it */
	void redirect(const std::string& from, const std::string& to)
	{
		m_service.GET(from.c_str(),
					  [this, to](HttpRequest*, HttpResponse* response)
					  { return response->Redirect(m_server->url(to), HTTP_STATUS_FOUND); });
	}

	/** Start the server, with a certificate for `name` valid `from` to `until`, seconds from now */
	void serve(const std::string& name = "localhost", long from = -86400, long until = 86400)
	{
		m_server = std::make_unique<HttpsServer>(m_service, cacheFolder() / "https", name, from, until);
	}

	/** Fetch `path` from the server, trusting its certificate, with the clock at `now` */
	std::expected<std::string, std::string> get(const std::string& path, std::time_t now = std::time(nullptr))
	{
		return Https::get(m_server->url(path), {.trusted = m_server->certificate(), .now = now});
	}

	hv::HttpService m_service;			   //!< What the server answers
	std::unique_ptr<HttpsServer> m_server; //!< The server
};

TEST_F(TestHttps, AFileComesFromAServerThatIsTrusted)
{
	serve();
	const auto file = get("/file");
	ASSERT_TRUE(file) << file.error();
	EXPECT_EQ(*file, "contents");
	EXPECT_FALSE(get("/missing")) << "it answers 404";
}

TEST_F(TestHttps, AServerThatIsntTrustedIsRefused)
{
	serve();
	EXPECT_FALSE(Https::get(m_server->url("/file"))) << "the authorities in the assets didn't issue its certificate";
	EXPECT_FALSE(Https::get(m_server->url("/file"), {.trusted = cacheFolder() / "missing.crt"}));
}

TEST_F(TestHttps, ACertificateForAnotherServerIsRefused)
{
	serve("github.com");
	EXPECT_FALSE(get("/file"));
}

TEST_F(TestHttps, ACertificateOutOfDateIsRefusedUnlessTheClockIsntSet)
{
	serve("localhost", -7200, -3600);
	EXPECT_FALSE(get("/file"));
	EXPECT_TRUE(get("/file", 0)) << "in 1970, as the screen starts: its dates can't be judged";

	// Who it is is still checked
	serve("github.com");
	EXPECT_FALSE(get("/file", 0));
}

TEST_F(TestHttps, RedirectsAreFollowedOnlyOverHttps)
{
	serve();
	const auto file = get("/moved");
	ASSERT_TRUE(file) << file.error();
	EXPECT_EQ(*file, "contents");
	EXPECT_FALSE(get("/plain"));
	EXPECT_FALSE(get("/loop"));
	EXPECT_FALSE(Https::get("http://localhost:1/file"));
}

TEST_F(TestHttps, ARedirectToAServerThatIsntTrustedIsRefused)
{
	serve();
	hv::HttpService other;
	other.GET("/file", [](HttpRequest*, HttpResponse* response) { return response->String("contents"); });
	const HttpsServer impostor(other, cacheFolder() / "impostor");
	m_service.GET("/away",
				  [&impostor](HttpRequest*, HttpResponse* response)
				  { return response->Redirect(impostor.url("/file"), HTTP_STATUS_FOUND); });
	EXPECT_FALSE(get("/away"));
}

TEST_F(TestHttps, TheAuthoritiesInTheAssetsAreThere)
{
	const std::string authorities = utils::readFileToString(Https::authorities());
	EXPECT_NE(authorities.find("BEGIN CERTIFICATE"), std::string::npos) << Https::authorities();
}

TEST_F(TestHttps, AHashIsInHexadecimal)
{
	EXPECT_EQ(Https::sha256("abc"), "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
}
