module mono.std.core.channels;

// chan<T>: очередь между потоками с ограниченным буфером. send ждёт, пока есть место, recv ждёт значение.
// Значение лежит в 8-байтовой ячейке, как ключ map: кодген пишет и читает его нужным типом прямо по адресу.

import mono.std.core.sync;
import mono.std.core.abi : MsPanicContext;
import mono.std.core.rt : ms_raise;

extern(C) nothrow @nogc
{
    void* GC_malloc(size_t size);
}

struct MsChan
{
    ulong* slots;  // кольцевой буфер, сборщик его просматривает: в ячейках бывают ссылки
    int capacity;
    int head;      // откуда читать
    int count;
    bool closed;
    MsMutex lock;
    MsCond notEmpty;
    MsCond notFull;
}

extern(C) MsChan* ms_chan_new(int capacity, int line, MsPanicContext* panic) nothrow @nogc
{
    if (capacity < 1) { ms_raise("channel capacity must be at least 1", line, panic); return null; }
    auto chan = cast(MsChan*) GC_malloc(MsChan.sizeof);
    chan.slots = cast(ulong*) GC_malloc(capacity * ulong.sizeof);
    chan.capacity = capacity;
    msMutexInit(&chan.lock);
    msCondInit(&chan.notEmpty);
    msCondInit(&chan.notFull);
    return chan;
}

extern(C) void ms_chan_send(MsChan* chan, ulong* value, int line, MsPanicContext* panic) nothrow @nogc
{
    msLock(&chan.lock);
    while (chan.count == chan.capacity && !chan.closed) msWait(&chan.notFull, &chan.lock);
    if (chan.closed)
    {
        msUnlock(&chan.lock);
        ms_raise("send on a closed channel", line, panic);
        return;
    }
    chan.slots[(chan.head + chan.count) % chan.capacity] = *value;
    chan.count++;
    msSignal(&chan.notEmpty);
    msUnlock(&chan.lock);
}

// 1: значение в *value. 0: канал закрыт и пуст, больше значений не будет
extern(C) int ms_chan_next(MsChan* chan, ulong* value) nothrow @nogc
{
    msLock(&chan.lock);
    while (chan.count == 0 && !chan.closed) msWait(&chan.notEmpty, &chan.lock);
    if (chan.count == 0)
    {
        msUnlock(&chan.lock);
        return 0;
    }
    *value = chan.slots[chan.head];
    chan.slots[chan.head] = 0; // чтобы буфер не держал объект для сборщика
    chan.head = (chan.head + 1) % chan.capacity;
    chan.count--;
    msSignal(&chan.notFull);
    msUnlock(&chan.lock);
    return 1;
}

extern(C) void ms_chan_recv(MsChan* chan, ulong* value, int line, MsPanicContext* panic) nothrow @nogc
{
    if (!ms_chan_next(chan, value)) ms_raise("receive from a closed channel", line, panic);
}

// Будит всех: ждущие recv дочитают остаток и получат конец, ждущие send получат панику
extern(C) void ms_chan_close(MsChan* chan, int line, MsPanicContext* panic) nothrow @nogc
{
    msLock(&chan.lock);
    const bool already = chan.closed;
    chan.closed = true;
    msBroadcast(&chan.notEmpty);
    msBroadcast(&chan.notFull);
    msUnlock(&chan.lock);
    if (already) ms_raise("close of a closed channel", line, panic);
}
