module mono.std.core.tasks;

// spawn(f) и wait(t): задача это поток ОС, который вызывает замыкание f.
// Начало MsTask совпадает с result<T> (CodeGenContext::getResultStruct): { i8 ok, i32 code, ptr error, T value },
// поэтому wait отдаёт саму задачу как result<T>. Значение кладёт туда переходник из кодгена, он знает тип T.

import mono.std.core.sync;
import mono.std.core.abi : MsPanicContext, ms_enter_threaded, stringFromCString;
import mono.std.core.rt : ms_stack_init;

extern(C) nothrow @nogc
{
    void* GC_malloc(size_t size);
}

// Переходник из кодгена: зовёт замыкание без параметров и пишет результат в поле value задачи
alias MsTaskThunk = extern(C) void function(void* closure, MsTask* task, MsPanicContext* panic) nothrow @nogc;

struct MsTask
{
    // --- раскладка result<T> ---
    bool ok;
    int code;
    const(char)* error;
    ulong value; // место под T до 8 байт: числа и ссылки
    // --- своё ---
    MsTaskThunk thunk;
    void* closure;
    MsMutex lock;
    MsCond finished;
    bool done;
}

private extern(C) void ms_task_main(void* argument) nothrow @nogc
{
    auto task = cast(MsTask*) argument; // ссылка на стеке потока держит задачу и замыкание живыми для сборщика
    MsPanicContext panic; // у каждого потока свой контекст паники и свой предел стека
    ms_stack_init(&panic);
    task.thunk(task.closure, task, &panic);

    msLock(&task.lock);
    task.ok = !panic.pending;
    task.code = panic.pending ? 1 : 0;
    // ms_raise уже сделал из message строку языка. При успехе error это "", как у ok(): ссылка не бывает null
    task.error = panic.pending ? panic.message : stringFromCString("");
    task.closure = null;
    task.done = true;
    msBroadcast(&task.finished);
    msUnlock(&task.lock);
}

extern(C) MsTask* ms_spawn(MsTaskThunk thunk, void* closure) nothrow @nogc
{
    ms_enter_threaded(); // до создания первого потока, пока поток один
    auto task = cast(MsTask*) GC_malloc(MsTask.sizeof); // обнулена, в ней есть ссылки
    task.thunk = thunk;
    task.closure = closure;
    msMutexInit(&task.lock);
    msCondInit(&task.finished);

    if (!msStartThread(&ms_task_main, task))
    {
        // Поток не создался: задача сразу готова с ошибкой, wait вернёт err
        task.code = 1;
        task.error = stringFromCString("cannot start a thread");
        task.closure = null;
        task.done = true;
        return task;
    }
    return task;
}

// Ждёт конец задачи. Можно звать сколько угодно раз и из любого потока
extern(C) MsTask* ms_wait(MsTask* task) nothrow @nogc
{
    msLock(&task.lock);
    while (!task.done) msWait(&task.finished, &task.lock);
    msUnlock(&task.lock);
    return task;
}
