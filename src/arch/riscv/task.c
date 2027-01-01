#include "arch/riscv/task.h"
#include "arch/riscv/paging.h"

struct capability {
    unsigned char type;
    unsigned char target;
    unsigned char rights;
};

struct fault {
    unsigned long cause;
    unsigned long program_counter;
    unsigned long value;
};

static struct trap_frame tasks[TASK_COUNT];
static struct fault faults[TASK_COUNT];
static struct capability capabilities[TASK_COUNT][CAP_COUNT] = {
    {{CAP_TYPE_ENDPOINT, 1, CAP_RIGHT_SEND | CAP_RIGHT_DELEGATE}, {CAP_TYPE_ENDPOINT, 2, CAP_RIGHT_RECEIVE}},
    {{CAP_TYPE_ENDPOINT, 0, CAP_RIGHT_RECEIVE}, {CAP_TYPE_ENDPOINT, 2, CAP_RIGHT_RECEIVE}},
    {{CAP_TYPE_ENDPOINT, 1, CAP_RIGHT_SEND}, {CAP_TYPE_ENDPOINT, 0, CAP_RIGHT_SEND}},
};
static unsigned int current_task;
static unsigned int runnable = (1U << TASK_COUNT) - 1;
static unsigned int sending;
static unsigned int receiving;
static unsigned int waiting_for_fault;
static unsigned int pending_fault;
static unsigned int send_to[TASK_COUNT];
static unsigned int receive_from[TASK_COUNT];
static unsigned int fault_from[TASK_COUNT];
static unsigned int send_slot[TASK_COUNT];
static unsigned int receive_slot[TASK_COUNT];
static unsigned int fault_slot[TASK_COUNT];
static unsigned long messages[TASK_COUNT];

static __attribute__((noinline)) void task_save(struct trap_frame *frame) {
    for (unsigned int i = 1; i < 32; i++) {
        tasks[current_task].registers[i] = frame->registers[i];
    }
    tasks[current_task].sepc = frame->sepc;
}

static __attribute__((noinline)) int task_next(struct trap_frame *frame) {
    for (unsigned int i = 0; i < TASK_COUNT; i++) {
        current_task = (current_task + 1) % TASK_COUNT;
        if (!(runnable & (1U << current_task))) {
            continue;
        }
        for (unsigned int register_index = 1; register_index < 32; register_index++) {
            frame->registers[register_index] = tasks[current_task].registers[register_index];
        }
        frame->sepc = tasks[current_task].sepc;
        paging_activate(current_task);
        return 1;
    }
    return 0;
}

static int task_capability(unsigned int slot, unsigned int right) {
    if (slot >= CAP_COUNT) {
        return -1;
    }

    const struct capability *capability = &capabilities[current_task][slot];
    unsigned int active = runnable | sending | receiving;
    if (capability->type != CAP_TYPE_ENDPOINT ||
        !(capability->rights & right) ||
        !(active & (1U << capability->target))) {
        return -1;
    }
    return capability->target;
}

void task_init(void (*second_entry)(void), void (*third_entry)(void)) {
    extern char __user_stack_top[];

    tasks[1].registers[2] = (unsigned long)__user_stack_top;
    tasks[1].sepc = (unsigned long)second_entry;
    tasks[2].registers[2] = (unsigned long)__user_stack_top;
    tasks[2].sepc = (unsigned long)third_entry;
    capabilities[0][2] = (struct capability){CAP_TYPE_TASK, 2, CAP_RIGHT_CONTROL};
    capabilities[2][3] = (struct capability){CAP_TYPE_TASK, 0, CAP_RIGHT_FAULT};
}

void task_yield(struct trap_frame *frame) {
    task_save(frame);
    (void)task_next(frame);
}

int task_stop(struct trap_frame *frame) {
    runnable &= ~(1U << current_task);
    sending &= ~(1U << current_task);
    receiving &= ~(1U << current_task);
    for (unsigned int task = 0; task < TASK_COUNT; task++) {
        if ((sending & (1U << task)) && send_to[task] == current_task) {
            sending &= ~(1U << task);
            runnable |= 1U << task;
            tasks[task].registers[10] = (unsigned long)-1;
        }
        if ((receiving & (1U << task)) && receive_from[task] == current_task) {
            receiving &= ~(1U << task);
            runnable |= 1U << task;
            tasks[task].registers[10] = (unsigned long)-1;
        }
        if ((waiting_for_fault & (1U << task)) && fault_from[task] == current_task &&
            !(pending_fault & (1U << current_task))) {
            waiting_for_fault &= ~(1U << task);
            runnable |= 1U << task;
            tasks[task].registers[10] = (unsigned long)-1;
        }
    }
    return task_next(frame);
}

int task_send(struct trap_frame *frame, unsigned int slot, unsigned long message) {
    int endpoint = task_capability(slot, CAP_RIGHT_SEND);
    if (endpoint < 0) {
        frame->registers[10] = (unsigned long)-1;
        return 1;
    }
    unsigned int target = (unsigned int)endpoint;
    if ((receiving & (1U << target)) && receive_from[target] == current_task) {
        receiving &= ~(1U << target);
        runnable |= 1U << target;
        tasks[target].registers[10] = message;
        frame->registers[10] = 0;
        return 1;
    }

    task_save(frame);
    messages[current_task] = message;
    send_slot[current_task] = slot;
    send_to[current_task] = target;
    sending |= 1U << current_task;
    runnable &= ~(1U << current_task);
    return task_next(frame);
}

int task_receive(struct trap_frame *frame, unsigned int slot) {
    int endpoint = task_capability(slot, CAP_RIGHT_RECEIVE);
    if (endpoint < 0) {
        frame->registers[10] = (unsigned long)-1;
        return 1;
    }
    unsigned int source = (unsigned int)endpoint;
    if ((sending & (1U << source)) && send_to[source] == current_task) {
        sending &= ~(1U << source);
        runnable |= 1U << source;
        tasks[source].registers[10] = 0;
        frame->registers[10] = messages[source];
        return 1;
    }

    task_save(frame);
    receive_slot[current_task] = slot;
    receive_from[current_task] = source;
    receiving |= 1U << current_task;
    runnable &= ~(1U << current_task);
    return task_next(frame);
}

int task_delegate(unsigned int source, unsigned int destination_capability,
    unsigned int destination_slot, unsigned int rights) {
    int endpoint = task_capability(source, CAP_RIGHT_DELEGATE);
    if (endpoint < 0 || destination_capability >= CAP_COUNT ||
        destination_slot >= CAP_COUNT || rights == 0 ||
        (rights & ~capabilities[current_task][source].rights) ||
        (rights & CAP_RIGHT_CONTROL)) {
        return -1;
    }

    const struct capability *destination =
        &capabilities[current_task][destination_capability];
    unsigned int active = runnable | sending | receiving;
    if (destination->type != CAP_TYPE_TASK ||
        !(destination->rights & CAP_RIGHT_CONTROL) ||
        !(active & (1U << destination->target)) ||
        capabilities[destination->target][destination_slot].type != CAP_TYPE_EMPTY) {
        return -1;
    }

    capabilities[destination->target][destination_slot] =
        (struct capability){CAP_TYPE_ENDPOINT, (unsigned char)endpoint,
        (unsigned char)(rights & ~CAP_RIGHT_CONTROL)};
    return 0;
}

int task_revoke(unsigned int task_capability, unsigned int slot) {
    if (task_capability >= CAP_COUNT || slot >= CAP_COUNT) {
        return -1;
    }

    const struct capability *destination =
        &capabilities[current_task][task_capability];
    unsigned int active = runnable | sending | receiving;
    if (destination->type != CAP_TYPE_TASK ||
        !(destination->rights & CAP_RIGHT_CONTROL) ||
        !(active & (1U << destination->target))) {
        return -1;
    }

    unsigned int target = destination->target;
    if (capabilities[target][slot].type == CAP_TYPE_EMPTY) {
        return -1;
    }
    capabilities[target][slot] = (struct capability){0};

    if ((sending & (1U << target)) && send_slot[target] == slot) {
        sending &= ~(1U << target);
        runnable |= 1U << target;
        tasks[target].registers[10] = (unsigned long)-1;
    }
    if ((receiving & (1U << target)) && receive_slot[target] == slot) {
        receiving &= ~(1U << target);
        runnable |= 1U << target;
        tasks[target].registers[10] = (unsigned long)-1;
    }
    if ((waiting_for_fault & (1U << target)) && fault_slot[target] == slot) {
        waiting_for_fault &= ~(1U << target);
        runnable |= 1U << target;
        tasks[target].registers[10] = (unsigned long)-1;
    }
    return 0;
}

static int task_resolve_control(unsigned int slot, unsigned int right) {
    if (slot >= CAP_COUNT) {
        return -1;
    }

    const struct capability *capability = &capabilities[current_task][slot];
    if (capability->type != CAP_TYPE_TASK ||
        !(capability->rights & right)) {
        return -1;
    }
    return capability->target;
}

static void task_report_fault(unsigned int task, unsigned int target) {
    tasks[target].registers[10] = task;
    tasks[target].registers[11] = faults[task].cause;
    tasks[target].registers[12] = faults[task].program_counter;
    tasks[target].registers[13] = faults[task].value;
}

int task_fault(struct trap_frame *frame) {
    unsigned int faulted = current_task;
    faults[faulted].cause = frame->scause;
    faults[faulted].program_counter = frame->sepc;
    faults[faulted].value = frame->stval;
    pending_fault |= 1U << faulted;

    for (unsigned int task = 0; task < TASK_COUNT; task++) {
        if ((waiting_for_fault & (1U << task)) &&
            fault_from[task] == faulted) {
            waiting_for_fault &= ~(1U << task);
            runnable |= 1U << task;
            pending_fault &= ~(1U << faulted);
            task_report_fault(faulted, task);
            break;
        }
    }
    return task_stop(frame);
}

int task_receive_fault(struct trap_frame *frame, unsigned int slot) {
    int target = task_resolve_control(slot, CAP_RIGHT_FAULT);
    if (target < 0) {
        frame->registers[10] = (unsigned long)-1;
        return 1;
    }

    unsigned int faulted = (unsigned int)target;
    if (pending_fault & (1U << faulted)) {
        frame->registers[10] = faulted;
        frame->registers[11] = faults[faulted].cause;
        frame->registers[12] = faults[faulted].program_counter;
        frame->registers[13] = faults[faulted].value;
        pending_fault &= ~(1U << faulted);
        return 1;
    }

    unsigned int active = runnable | sending | receiving | waiting_for_fault;
    if (!(active & (1U << faulted))) {
        frame->registers[10] = (unsigned long)-1;
        return 1;
    }

    task_save(frame);
    fault_from[current_task] = faulted;
    fault_slot[current_task] = slot;
    waiting_for_fault |= 1U << current_task;
    runnable &= ~(1U << current_task);
    return task_next(frame);
}
