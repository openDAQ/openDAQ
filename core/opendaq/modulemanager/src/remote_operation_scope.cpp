#include <opendaq/remote_operation_scope.h>

BEGIN_NAMESPACE_OPENDAQ

static thread_local bool remoteOperation = false;

RemoteOperationScope::RemoteOperationScope(bool remote)
    : outerRemote(remoteOperation)
{
    remoteOperation = outerRemote || remote;
}

RemoteOperationScope::~RemoteOperationScope()
{
    remoteOperation = outerRemote;
}

bool RemoteOperationScope::IsRemote()
{
    return remoteOperation;
}

END_NAMESPACE_OPENDAQ
