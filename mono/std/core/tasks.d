module mono.std.core.tasks;

// spawn(f) и wait(t): задача это поток ОС, который вызывает замыкание f.
// Начало MsTask совпадает с result<T> (CodeGenContext::getResultStruct): { i8 ok, i32 code, ptr error, T value },
// поэтому wait отдаёт саму задачу как result<T>. Значение кладёт туда переходник из кодгена, он знает тип T.

import core.sys.posix.pthread;
import mono.std.core.abi : MsPanicContext, ms_enter_threaded, stringFromCString;
import mono.std.core.rt : ms_stack_init;

extern(C) nothrow @nogc
{
    void* GC_malloc(size_t size);
    int GC_pthread_create(pthread_t*, const pthread_attr_t*, void* function(void*) nothrow @nogc, void*);
    int GC_pthread_detach(pthread_t);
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
    pthread_mutex_t lock;
    pthread_cond_t finished;
    bool done;
}

private extern(C) void* taskMain(void* argument) nothrow @nogc
{
    auto task = cast(MsTask*) argument; // ссылка на стеке потока держит задачу и замыкание живыми для сборщика
    MsPanicContext panic; // у каждого потока свой контекст паники и свой предел стека
    ms_stack_init(&panic);
    task.thunk(task.closure, task, &panic);

    pthread_mutex_lock(&task.lock);
    task.ok = !panic.pending;
    if (panic.pending)
    {
        task.code = 1;
        task.error = panic.message; // ms_raise уже сделал из него строку языка
    }
    task.closure = null;
    task.done = true;
    pthread_cond_broadcast(&task.finished);
    pthread_mutex_unlock(&task.lock);
    return null;
}

extern(C) MsTask* ms_spawn(MsTaskThunk thunk, void* closure) nothrow @nogc
{
    ms_enter_threaded(); // до создания первого потока, пока поток один
    auto task = cast(MsTask*) GC_malloc(MsTask.sizeof); // обнулена, в ней есть ссылки
    task.thunk = thunk;
    task.closure = closure;
    pthread_mutex_init(&task.lock, null);
    pthread_cond_init(&task.finished, null);

    pthread_t thread;
    if (GC_pthread_create(&thread, null, &taskMain, task) != 0)
    {
        // Поток не создался: задача сразу готова с ошибкой, wait вернёт err
        task.code = 1;
        task.error = stringFromCString("cannot start a thread");
        task.closure = null;
        task.done = true;
        return task;
    }
    GC_pthread_detach(thread); // результат забирает wait, join не нужен
    return task;
}

// Ждёт конец задачи. Можно звать сколько угодно раз и из любого потока
extern(C) MsTask* ms_wait(MsTask* task) nothrow @nogc
{
    pthread_mutex_lock(&task.lock);
    while (!task.done) pthread_cond_wait(&task.finished, &task.lock);
    pthread_mutex_unlock(&task.lock);
    return task;
}
