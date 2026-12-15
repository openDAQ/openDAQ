# opendaq-cmake-utils older than 1.2.0, declared first by another project of a super-build, lack the
# function: the libraries then look for an installed OpenSSL, as before
if (COMMAND opendaq_complete_openssl_dependency)
    opendaq_complete_openssl_dependency()
endif()
