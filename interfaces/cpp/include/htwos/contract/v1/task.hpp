#ifndef HTWOS_CONTRACT_V1_TASK_HPP
#define HTWOS_CONTRACT_V1_TASK_HPP

#include "htwos/contract/v1/common.hpp"
#include "htwos/task/v1/task.pb.h"

namespace htwos::contract::v1 {

inline constexpr char kTaskContract[] = "task@1.0.0";

namespace task = ::htwos::task::v1;

using TaskService = task::TaskService;
using TaskSpec = task::TaskSpec;
using TaskRecord = task::TaskRecord;
using TaskState = task::TaskState;
using TaskEvent = task::TaskEvent;
using CreateTaskRequest = task::CreateTaskRequest;

}  // namespace htwos::contract::v1

#endif  // HTWOS_CONTRACT_V1_TASK_HPP