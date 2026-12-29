// clang-format off
// Compile the header on its own and verify that a second inclusion is harmless.
#include "comms/http_server.hpp"
#include "comms/http_server.hpp"
// clang-format on

#include <atomic>
#include <chrono>
#include <iostream>
#include <source_location>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>

namespace
{
  using namespace std::chrono_literals;

  void require(
      bool condition,
      std::string_view message,
      std::source_location location = std::source_location::current()
  )
  {
    if (!condition)
      throw std::runtime_error(std::to_string(location.line()) + ": " + std::string(message));
  }

  std::string ice_username(const std::string& answer)
  {
    const auto start = answer.find("a=ice-ufrag:");
    require(start != std::string::npos, "SDP answer is missing an ICE username");
    return answer.substr(start, answer.find_first_of("\r\n", start) - start);
  }

  void test_http_server(bool expect_assets)
  {
    // Use an available port to avoid a fixed port shared by the test cases.
    httplib::Server port_probe;
    const auto server_port = port_probe.bind_to_any_port("0.0.0.0");
    require(server_port > 0, "Could not find an available TCP port");
    port_probe.stop();

    std::atomic<bool> missing_assets{false};
    std::atomic<bool> invalid_offer_reported{false};
    HttpServer server(
        static_cast<uint16_t>(server_port),
        3'000,
        [] {},
        [] {},
        [](auto) {},
        [](auto) {},
        [&](std::error_code error) {
          if (error == HttpServerErrorCode::web_interface_unavailable)
            missing_assets = true;
          if (error == HttpServerErrorCode::offer_rejected)
            invalid_offer_reported = true;
        }
    );

    require(missing_assets != expect_assets, "Unexpected Web UI diagnostic");
    require(server.start(), "HTTP server failed to start");
    const std::byte payload{0x42};
    const auto unopened_channel = server.send_reliable(&payload, 1);
    const auto unopened_track = server.send_frame(&payload, 1, rtc::FrameInfo{0});
    require(
        !unopened_channel && unopened_channel.error() == HttpServerErrorCode::not_ready,
        "Unopened channel should report not_ready"
    );
    require(
        !unopened_track && unopened_track.error() == HttpServerErrorCode::not_ready,
        "Unopened track should report not_ready"
    );

    httplib::Client client("127.0.0.1", server_port);
    client.set_read_timeout(6s);
    const auto index = client.Get("/");
    require(index && index->status == (expect_assets ? 200 : 404), "Unexpected HTTP index status");
    if (expect_assets)
      require(index->body == "comms test index\n", "The mounted index had unexpected content");

    const auto oversized_offer =
        client.Post("/offer", std::string(64 * 1'024 + 1, 'x'), "application/sdp");
    require(
        oversized_offer && oversized_offer->status == 413,
        "Oversized offer should return HTTP 413"
    );
    require(!invalid_offer_reported, "Oversized offer reached SDP validation");

    const auto invalid_offer = client.Post("/offer", "v=0\r\n", "application/sdp");
    require(
        invalid_offer && invalid_offer->status == 400 && invalid_offer_reported,
        "Invalid offer should return HTTP 400 and report a diagnostic"
    );

    rtc::PeerConnection client_peer;
    const auto data_channel = client_peer.createDataChannel("reliable");
    const auto deadline = std::chrono::steady_clock::now() + 4s;
    while (
        client_peer.gatheringState() != rtc::PeerConnection::GatheringState::Complete
        && std::chrono::steady_clock::now() < deadline
    )
      std::this_thread::sleep_for(5ms);
    const auto offer = client_peer.localDescription();
    require(
        offer && client_peer.gatheringState() == rtc::PeerConnection::GatheringState::Complete,
        "Test peer could not generate an ICE offer"
    );

    const auto send_offer = [&] {
      return client.Post("/offer", std::string(*offer), "application/sdp");
    };
    auto first_answer = send_offer();
    for (int attempt = 0; first_answer && first_answer->status == 503 && attempt < 100; ++attempt) {
      std::this_thread::sleep_for(10ms);
      first_answer = send_offer();
    }
    require(
        first_answer && first_answer->status == 200,
        "Valid offer after a rejected offer failed"
    );
    const rtc::Description answer(first_answer->body, "answer");
    require(answer.role() != rtc::Description::Role::ActPass, "Answer had an offer's DTLS role");
    require(answer.mediaCount() == offer->mediaCount(), "Answer added an unoffered media section");
    const auto first_username = ice_username(first_answer->body);

    const auto repeated_answer = send_offer();
    require(repeated_answer && repeated_answer->status == 200, "Repeated offer failed");
    require(ice_username(repeated_answer->body) == first_username, "Repeated offer changed peers");

    const auto disconnected = client.Post("/disconnect");
    require(disconnected && disconnected->status == 200, "Disconnect failed");
    const auto replacement_answer = send_offer();
    require(
        replacement_answer && replacement_answer->status == 200,
        "Offer after disconnect failed"
    );
    require(
        ice_username(replacement_answer->body) != first_username,
        "Disconnect completed before the peer was replaced"
    );

    require(server.stop(), "First stop did not join the listener");
    require(!server.stop(), "Repeated stop found an active listener");
  }
}  // namespace

int main(int argument_count, char** arguments)
{
  try {
    require(argument_count == 2, "Pass the expected asset state");
    test_http_server(std::string_view(arguments[1]) == "present");
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
