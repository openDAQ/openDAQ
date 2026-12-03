opendaq_dependency(
    NAME                native_streaming
    REQUIRED_VERSION    1.0.26
    GIT_REPOSITORY      https://github.com/openDAQ/libNativeStreaming.git
    GIT_REF             feature/reject-mismatched-tls
    EXPECT_TARGET       daq::native_streaming
)
