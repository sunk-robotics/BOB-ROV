#pragma once

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <fstream>
#include <functional>
#include <future>
#include <memory>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <string>
#include <system_error>
#include <thread>
#include <type_traits>
#include <utility>

#include "ament_index_cpp/get_package_share_directory.hpp"
#include "httplib.h"
#include "rtc/rtc.hpp"

/// Failures reported by the HTTP listener, peer lifecycle, and send operations.
enum class HttpServerErrorCode : uint8_t {
  peer_connection_failed = 1,
  no_local_description,
  ice_gathering_time_out,
  not_ready,
  send_failed,
  peer_replacement_failed,
  server_start_failed,
  offer_rejected,
  offer_negotiation_failed,
  web_interface_unavailable
};

struct HttpServerErrorCategory : std::error_category {
  [[nodiscard]] const char *name() const noexcept override { return "HttpServer"; }

  [[nodiscard]] std::string message(int ev) const override
  {
    switch (static_cast<HttpServerErrorCode>(ev)) {
      case HttpServerErrorCode::peer_connection_failed:
        return "Peer connection state updated to Failed, attempting reconnection!";
      case HttpServerErrorCode::no_local_description:
        return "No local SPD description available despite waiting for ICE!";
      case HttpServerErrorCode::ice_gathering_time_out:
        return "ICE gathering exceeded provided timeout period! Attempting reconnection!";
      case HttpServerErrorCode::not_ready:
        return "Channel or track is not open";
      case HttpServerErrorCode::send_failed: return "Failed to send message over channel/track!";
      case HttpServerErrorCode::peer_replacement_failed:
        return "Failed to replace the WebRTC peer connection";
      case HttpServerErrorCode::server_start_failed:
        return "Failed to initialize the WebRTC HTTP server";
      case HttpServerErrorCode::offer_rejected:
        return "Rejected an invalid WebRTC offer";
      case HttpServerErrorCode::offer_negotiation_failed:
        return "WebRTC offer negotiation failed";
      case HttpServerErrorCode::web_interface_unavailable:
        return "Web UI unavailable: could not serve the topside package's web interface or configuration";
      default: return "Unknown HttpServerError";
    }
  }
};

[[nodiscard]] inline const HttpServerErrorCategory &http_server_error_category()
{
  static HttpServerErrorCategory instance;
  return instance;
}

[[nodiscard]] inline std::error_code make_error_code(HttpServerErrorCode e) noexcept
{ return {static_cast<int>(e), http_server_error_category()}; }

namespace std {
template <> struct is_error_code_enum<HttpServerErrorCode> : true_type {};
} // namespace std

/// Serves topside assets and owns signaling and transport for one WebRTC peer.
/// Callbacks can run on worker threads. Keep captured state alive through shutdown
/// and avoid calling lifecycle methods from callbacks.
class HttpServer {
public:
  // Taken from
  // https://developer.mozilla.org/en-US/docs/Web/API/RTCPeerConnection/iceConnectionState

  // A usable pairing of local and remote candidates has been found for all components of the
  // connection, and the connection has been established. It is possible that gathering is still
  // underway, and it is also possible that the ICE agent is still checking candidates against one
  // another looking for a better connection to use.
  using ConnectedCb = std::function<void()>;

  // Checks to ensure that components are still connected failed for at least one component of the
  // RTCPeerConnection. This is a less stringent test than failed and may trigger intermittently and
  // resolve just as spontaneously on less reliable networks, or during temporary disconnections.
  // When the problem resolves, the connection may return to the connected state.
  using DisconnectedCb = std::function<void()>;

  using UnreliableMessageCb = std::function<void(rtc::message_variant)>;
  using ReliableMessageCb = std::function<void(rtc::message_variant)>;

  using ErrorCb = std::function<void(std::error_code)>;

  /// Configure signaling and mount the assets before opening the listener.
  /// @param port TCP port on which to listen on all IPv4 interfaces.
  /// @param sdp_gathering_timeout_ms Maximum wait for server ICE gathering in milliseconds.
  /// @param on_connected Callback for the peer's Connected state.
  /// @param on_disconnected Callback for the peer's Disconnected state.
  /// @param on_unreliable_msg Callback for messages on the channel labeled unreliable.
  /// @param on_reliable_msg Callback for messages on the channel labeled reliable.
  /// @param on_err Optional diagnostic callback. Asset errors can invoke it during construction.
  HttpServer(
      uint16_t port,
      uint16_t sdp_gathering_timeout_ms,
      ConnectedCb on_connected,
      DisconnectedCb on_disconnected,
      UnreliableMessageCb on_unreliable_msg,
      ReliableMessageCb on_reliable_msg,
      ErrorCb on_err)
      : port_(port), sdp_gathering_timeout_(sdp_gathering_timeout_ms), on_connected_(on_connected),
        on_disconnected_(on_disconnected), on_unreliable_message_(on_unreliable_msg),
        on_reliable_message_(on_reliable_msg), on_error_(on_err)
  {
    // Leave workers available for static files while signaling requests wait.
    constexpr size_t worker_count = 4;
    constexpr size_t maximum_queued_connections = 16;
    srv_.new_task_queue = [] {
      return new httplib::ThreadPool(worker_count, worker_count, maximum_queued_connections);
    };

    constexpr size_t maximum_signaling_body_bytes = 64 * 1024;
    srv_.set_payload_max_length(maximum_signaling_body_bytes);
    mount_web_interface();
    mount_topside_configuration();

    srv_.Post("/offer", [this](auto &req, auto &res) { handle_post_offer(req, res); });
    srv_.Post("/disconnect", [this](auto &req, auto &res) { handle_post_disconnect(req, res); });
  }

  /// Bind the listener, initialize the peer, and start the worker threads.
  /// @return True when the listener starts, or false on failure or invalid lifecycle state.
  [[nodiscard]] bool start()
  {
    std::lock_guard lifecycle_lock(lifecycle_mutex_);
    if (reconnect_stop_ || srv_thread_.joinable() || reconnect_thread_.joinable())
      return false;

    if (!srv_.bind_to_port("0.0.0.0", port_))
      return false;

    try {
      // Initialize the peer before the listener dispatches any requests.
      create_peer_connection();
      start_reconnect_worker();
      srv_thread_ = std::thread([this] {
        try {
          srv_.listen_after_bind();
        } catch (...) {
          srv_.decommission();
          report_error(HttpServerErrorCode::server_start_failed);
        }
      });
      srv_.wait_until_ready();
      if (srv_.is_running())
        return true;
    } catch (...) {
      report_error(HttpServerErrorCode::server_start_failed);
    }

    static_cast<void>(stop_locked());
    return false;
  }

  /// Drain HTTP work, join workers, and close the peer.
  /// @return True if the call joined a listener thread. A stopped server cannot restart.
  [[nodiscard]] bool stop()
  {
    std::lock_guard lifecycle_lock(lifecycle_mutex_);
    return stop_locked();
  }

  /// Local send outcome. Delivery to the remote peer is unconfirmed.
  enum class SendStatus {
    sent_immediately,      ///< The transport reported an immediate send.
    not_sent_immediately,  ///< SCTP may have buffered the message. Retrying can duplicate it.
    skipped_backpressure,  ///< An unreliable send was skipped because data was already buffered.
    frame_submitted       ///< The libdatachannel frame API returned without error.
  };

  /// Send a binary message on the channel labeled unreliable, skipping buffered sends.
  /// @param data Non-null buffer readable for size bytes until the call returns.
  /// @param size Payload length in bytes, at most the channel's maximum message size.
  /// @return A local send status, not_ready for a closed channel, or send_failed on error.
  [[nodiscard]] std::expected<SendStatus, std::error_code> send_unreliable(
      const std::byte *data, size_t size)
  {
    std::lock_guard lock(unreliable_channel_mutex_);
    return send_data_channel(unreliable_channel_, data, size, /*skip_if_buffered=*/true);
  }

  /// Send a binary message on the channel labeled reliable, allowing transport buffering.
  /// @param data Non-null buffer readable for size bytes until the call returns.
  /// @param size Payload length in bytes, at most the channel's maximum message size.
  /// @return A local send status, not_ready for a closed channel, or send_failed on error.
  [[nodiscard]] std::expected<SendStatus, std::error_code> send_reliable(
      const std::byte *data, size_t size)
  {
    std::lock_guard lock(reliable_channel_mutex_);
    return send_data_channel(reliable_channel_, data, size, /*skip_if_buffered=*/false);
  }

  /// Submit encoded H.264 using start-code-separated NAL units to the video track.
  /// @param data Non-null buffer readable for size bytes until the call returns.
  /// @param size Encoded frame length in bytes.
  /// @param info Frame timing information for the libdatachannel packetizer.
  /// @return frame_submitted on submission, not_ready without an open sending track,
  /// or send_failed on error.
  [[nodiscard]] std::expected<SendStatus, std::error_code> send_frame(
      const std::byte *data, size_t size, rtc::FrameInfo info)
  {
    std::lock_guard lock(track_mutex_);
    try {
      if (!track_ || !track_->isOpen())
        return std::unexpected(make_error_code(HttpServerErrorCode::not_ready));
      if (!data)
        return std::unexpected(make_error_code(HttpServerErrorCode::send_failed));

      const auto direction = track_->description().direction();
      if (direction != rtc::Description::Direction::SendOnly
          && direction != rtc::Description::Direction::SendRecv)
        return std::unexpected(make_error_code(HttpServerErrorCode::not_ready));

      track_->sendFrame(data, size, info);
      return SendStatus::frame_submitted;
    } catch (...) {
      return std::unexpected(make_error_code(HttpServerErrorCode::send_failed));
    }
  }

  /// Stop the listener and release the peer before destroying callback storage.
  ~HttpServer()
  {
    static_cast<void>(stop());
  }

private:
  void mount_web_interface()
  {
    try {
      const auto webgui_directory =
          std::filesystem::path(ament_index_cpp::get_package_share_directory("topside")) / "webgui";
      // Ament's symlink install links individual assets outside the install directory.
      // Mount their actual directory so httplib can keep its path containment checks.
      const auto index_path = std::filesystem::canonical(webgui_directory / "index.html");
      if (std::filesystem::is_regular_file(index_path)
          && std::ifstream(index_path).good()
          && srv_.set_mount_point("/", index_path.parent_path().string()))
        return;
    } catch (const std::exception&) {
      // Signaling can still run when the statica i am trying to write the topside for a assets are unavailable.
    }
    report_error(HttpServerErrorCode::web_interface_unavailable);
  }

  void mount_topside_configuration()
  {
    try {
      const auto configuration_file = std::filesystem::canonical(
          std::filesystem::path(ament_index_cpp::get_package_share_directory("topside")) / "config"
          / "input.yaml");
      if (srv_.set_mount_point("/config", configuration_file.parent_path().string()))
        return;
    } catch (const std::exception&) {
      // Telemetry can still run; the browser reports that controls are disabled.
    }
    report_error(HttpServerErrorCode::web_interface_unavailable);
  }

  void start_reconnect_worker()
  {
    // A dedicated reconnect thread is necessary because create_peer_connection() and
    // close_peer_connection() modify the state of the peer connection on a thread controlled by
    // that same peer connection. This could potentially be unsafe because of whatever internal
    // locks the library holds.
    //
    // A detached thread is not used because if the connection repeatedly fails, each failure would
    // spawn a new detached thread, creating an unbounded number of threads the dedicated thread is
    // less resource intensive and is easier to clean up in stop().
    reconnect_thread_ = std::thread([this] {
      while (true) {
        std::unique_lock lock(reconnect_mutex_);
        reconnect_cv_.wait(lock, [this] { return reconnect_requested_ || reconnect_stop_; });

        // reconnect stop is just a flag to wake up the thread so it can be joined
        if (reconnect_stop_)
          return;

        reconnect_requested_ = false;
        auto disconnect_completion = std::move(pending_disconnect_);
        lock.unlock();

        bool replaced = true;
        try {
          close_peer_connection();
          create_peer_connection();
        } catch (...) {
          replaced = false;
        }
        if (disconnect_completion)
          disconnect_completion->set_value(replaced);
        if (!replaced)
          report_error(HttpServerErrorCode::peer_replacement_failed);
      }
    });
  }

  // The caller owns lifecycle_mutex_ throughout shutdown.
  [[nodiscard]] bool stop_locked()
  {
    if (reconnect_stop_)
      return false;

    // Joining the listener drains the HTTP workers while the peer is still available.
    const bool had_listener = srv_thread_.joinable();
    srv_.stop();
    if (had_listener)
      srv_thread_.join();

    {
      std::lock_guard lock(reconnect_mutex_);
      reconnect_stop_ = true;
    }
    reconnect_cv_.notify_one();
    if (reconnect_thread_.joinable())
      reconnect_thread_.join();

    try {
      close_peer_connection();
    } catch (...) {
      report_error(HttpServerErrorCode::peer_connection_failed);
    }
    return had_listener;
  }

  void report_error(HttpServerErrorCode error) noexcept
  {
    try {
      if (on_error_)
        on_error_(error);
    } catch (...) {
      // An error callback must not interrupt cleanup or terminate a worker.
    }
  }

  [[nodiscard]] static std::expected<SendStatus, std::error_code> send_data_channel(
      const std::shared_ptr<rtc::DataChannel> &channel,
      const std::byte *data,
      size_t size,
      bool skip_if_buffered)
  {
    try {
      if (!channel || !channel->isOpen())
        return std::unexpected(make_error_code(HttpServerErrorCode::not_ready));
      if (!data || size > channel->maxMessageSize())
        return std::unexpected(make_error_code(HttpServerErrorCode::send_failed));

      if (skip_if_buffered && channel->bufferedAmount() != 0)
        return SendStatus::skipped_backpressure;

      if (channel->send(data, size))
        return SendStatus::sent_immediately;

      // SCTP also returns false if the transport disconnects before it can queue the message.
      return SendStatus::not_sent_immediately;
    } catch (...) {
      return std::unexpected(make_error_code(HttpServerErrorCode::send_failed));
    }
  }

  void create_peer_connection()
  {

    rtc::Configuration config;
    // HTTP signaling only answers client offers. Automatic renegotiation can replace the
    // answer with a new offer when the client leaves out the server's video track.
    config.disableAutoNegotiation = true;
    auto peer_connection = std::make_shared<rtc::PeerConnection>(config);

    peer_connection->onStateChange([this](rtc::PeerConnection::State state) {
      switch (state) {
        case rtc::PeerConnection::State::Connected: on_connected_(); break;
        case rtc::PeerConnection::State::Disconnected: on_disconnected_(); break;
        case rtc::PeerConnection::State::Failed: {
          report_error(HttpServerErrorCode::peer_connection_failed);
          {
            std::lock_guard lock(reconnect_mutex_);
            reconnect_requested_ = true;
          }
          reconnect_cv_.notify_one();
          break;
        }
        case rtc::PeerConnection::State::Connecting:
        case rtc::PeerConnection::State::Closed:
        case rtc::PeerConnection::State::New: break;
      }
    });

    peer_connection->onDataChannel([this, owner = std::weak_ptr(peer_connection)](std::shared_ptr<rtc::DataChannel> channel) {
      const auto peer = owner.lock();
      const bool is_unreliable = channel->label() == "unreliable";
      if (!peer || (!is_unreliable && channel->label() != "reliable"))
        return;

      {
        std::scoped_lock lock(peer_connection_mutex_, is_unreliable ? unreliable_channel_mutex_ : reliable_channel_mutex_);
        if (peer_connection_ != peer || peer_needs_replacement_)
          return;
        (is_unreliable ? unreliable_channel_ : reliable_channel_) = channel;
      }
      channel->onMessage(is_unreliable ? on_unreliable_message_ : on_reliable_message_);
    });

    auto video = rtc::Description::Video("video", rtc::Description::Direction::SendOnly);
    video.addH264Codec(96); // first available payload type
    // SSRC can be any number
    // Supposed to be random but this is only to avoid collisions
    // With one stream this is fine and simpler, avoiding other possible mistakes
    video.addSSRC(1, "front-camera");

    auto track = peer_connection->addTrack(video);

    auto rtpConfig = std::make_shared<rtc::RtpPacketizationConfig>(
        1, "front-camera", 96, rtc::H264RtpPacketizer::ClockRate);

    // ffmpeg_image_transport uses StartSequence encoding
    auto packetizer =
        make_shared<rtc::H264RtpPacketizer>(rtc::NalUnit::Separator::StartSequence, rtpConfig);

    // add sr reporter to provide wall clock data along with the packet time
    // should enable a smoother playback on topside for minimal cost
    auto srReporter = std::make_shared<rtc::RtcpSrReporter>(rtpConfig);
    packetizer->addToChain(srReporter);

    // allow resending dropped video frames
    auto nackResponder = std::make_shared<rtc::RtcpNackResponder>();
    packetizer->addToChain(nackResponder);

    track->setMediaHandler(packetizer);

    {
      std::lock_guard lock(track_mutex_);
      track_ = track;
    }

    std::lock_guard lock(peer_connection_mutex_);
    peer_connection_ = peer_connection;
    peer_needs_replacement_ = false;
  };

  void close_peer_connection()
  {
    std::shared_ptr<rtc::PeerConnection> closed_peer;
    {
      std::scoped_lock lock(unreliable_channel_mutex_, reliable_channel_mutex_, track_mutex_, peer_connection_mutex_);
      closed_peer = std::move(peer_connection_);
      unreliable_channel_.reset();
      reliable_channel_.reset();
      track_.reset();
    }

    if (closed_peer)
      closed_peer->close();
  }

  // Called with peer_connection_mutex_ held so no offer can reuse the failed peer.
  void request_peer_replacement()
  {
    peer_needs_replacement_ = true;
    {
      std::lock_guard reconnect_lock(reconnect_mutex_);
      reconnect_requested_ = true;
    }
    reconnect_cv_.notify_one();
  }

  struct GatheringState {
    std::promise<void> complete;
    std::atomic<bool> fired{false};
  };

  void handle_post_offer(const httplib::Request &req, httplib::Response &res)
  {
    // A second offer must not replace the first offer's ICE callback.
    std::unique_lock offer_lock(offer_mutex_, std::try_to_lock);
    if (!offer_lock.owns_lock()) {
      res.status = 409;
      res.set_content("Another offer is in progress", "text/plain");
      return;
    }

    std::optional<rtc::Description> offer;
    try {
      offer.emplace(req.body, "offer");
    } catch (const std::invalid_argument&) {
      report_error(HttpServerErrorCode::offer_rejected);
      res.status = 400;
      res.set_content("Invalid WebRTC offer", "text/plain");
      return;
    } catch (...) {
      report_error(HttpServerErrorCode::offer_negotiation_failed);
      res.status = 500;
      res.set_content("Could not read WebRTC offer", "text/plain");
      return;
    }

    using IceGatheringState = rtc::PeerConnection::GatheringState;

    // The callback may run after the request has finished waiting.
    auto gathering_state = std::make_shared<GatheringState>();
    auto completion = gathering_state->complete.get_future();
    std::shared_ptr<rtc::PeerConnection> peer;
    bool already_complete = false;
    int negotiation_error = 0;
    {
      std::lock_guard lock(peer_connection_mutex_);
      peer = peer_connection_;
      if (!peer || peer_needs_replacement_) {
        res.status = 503;
        res.set_content("Peer connection unavailable", "text/plain");
        return;
      }

      try {
        peer->onGatheringStateChange([gathering_state](IceGatheringState state) {
          if (state == IceGatheringState::Complete && !gathering_state->fired.exchange(true))
            gathering_state->complete.set_value();
        });
        peer->setRemoteDescription(std::move(*offer));
        peer->setLocalDescription(rtc::Description::Type::Answer);
        already_complete = peer->gatheringState() == IceGatheringState::Complete;
      } catch (const std::invalid_argument&) {
        negotiation_error = 400;
        request_peer_replacement();
      } catch (...) {
        negotiation_error = 500;
        request_peer_replacement();
      }
    }

    if (negotiation_error != 0) {
      const bool invalid_offer = negotiation_error == 400;
      report_error(invalid_offer ? HttpServerErrorCode::offer_rejected
                                 : HttpServerErrorCode::offer_negotiation_failed);
      res.status = negotiation_error;
      res.set_content(invalid_offer ? "Invalid WebRTC offer" : "WebRTC negotiation failed",
                      "text/plain");
      return;
    }

    if (!already_complete)
      completion.wait_for(std::chrono::milliseconds(sdp_gathering_timeout_));

    std::optional<std::string> desc_res;
    bool timed_out = false;
    {
      std::lock_guard lock(peer_connection_mutex_);
      if (peer_connection_ != peer) {
        res.status = 503;
        res.set_content("Peer connection replaced during negotiation", "text/plain");
        return;
      }

      timed_out = peer->gatheringState() != IceGatheringState::Complete;
      peer->onGatheringStateChange(nullptr);
      if (timed_out) {
        request_peer_replacement();
      } else {
        desc_res = peer->localDescription();
        if (!desc_res)
          request_peer_replacement();
      }
    }

    if (timed_out) {
      report_error(HttpServerErrorCode::ice_gathering_time_out);
      res.status = 504;
      res.set_content("ICE gathering timed out", "text/plain");
      return;
    }

    if (!desc_res) {
      // also shouldn't happen
      // (we did just wait till we got a local description but better safe than no ROV)
      report_error(HttpServerErrorCode::no_local_description);
      res.status = 500;
      res.set_content("No local description available", "text/plain");
    } else {
      res.status = 200;
      res.set_content(std::string(desc_res.value()), "text/plain");
    }
  };

  void handle_post_disconnect([[maybe_unused]] const httplib::Request &req, httplib::Response &res)
  {
    std::unique_lock disconnect_lock(disconnect_mutex_, std::try_to_lock);
    if (!disconnect_lock.owns_lock()) {
      res.status = 409;
      res.set_content("Another disconnect is in progress", "text/plain");
      return;
    }

    auto disconnect_completion = std::make_shared<std::promise<bool>>();
    auto completion = disconnect_completion->get_future();
    {
      std::lock_guard lock(reconnect_mutex_);
      if (reconnect_stop_ || pending_disconnect_) {
        res.status = 503;
        res.set_content("Peer replacement unavailable", "text/plain");
        return;
      }
      pending_disconnect_ = std::move(disconnect_completion);
      reconnect_requested_ = true;
    }
    reconnect_cv_.notify_one();

    if (completion.wait_for(std::chrono::seconds(5)) != std::future_status::ready) {
      res.status = 504;
      res.set_content("Peer replacement timed out", "text/plain");
      return;
    }
    if (!completion.get()) {
      res.status = 503;
      res.set_content("Could not replace peer connection", "text/plain");
      return;
    }

    res.status = 200;
    res.set_content("Disconnected OK", "text/plain");
  };

  const uint16_t port_;

  const uint16_t sdp_gathering_timeout_;

  const ConnectedCb on_connected_;
  const DisconnectedCb on_disconnected_;
  const UnreliableMessageCb on_unreliable_message_;
  const ReliableMessageCb on_reliable_message_;
  const ErrorCb on_error_;

  std::mutex lifecycle_mutex_;
  httplib::Server srv_;
  std::thread srv_thread_;

  std::mutex reconnect_mutex_;
  std::thread reconnect_thread_;
  std::condition_variable reconnect_cv_;
  std::shared_ptr<std::promise<bool>> pending_disconnect_;
  bool reconnect_requested_ = false;
  bool reconnect_stop_ = false;

  std::mutex offer_mutex_;
  std::mutex disconnect_mutex_;

  std::mutex unreliable_channel_mutex_;
  std::shared_ptr<rtc::DataChannel> unreliable_channel_;
  std::mutex reliable_channel_mutex_;
  std::shared_ptr<rtc::DataChannel> reliable_channel_;

  std::mutex track_mutex_;
  std::shared_ptr<rtc::Track> track_;

  std::mutex peer_connection_mutex_;
  std::shared_ptr<rtc::PeerConnection> peer_connection_;
  bool peer_needs_replacement_ = false;
};
