namespace P5SHighFps.Native;

/// <summary>
/// The memory operations the patch code needs. Implemented by <see cref="RemoteProcess"/> for a live game process and
/// by the offline <c>PatchGen</c> tool (tools/PatchGen) that generates the data used by the in-process dinput8 proxy.
/// </summary>
interface IMemory
{
    byte[] Read(long addr, int n);
    int ReadInt(long addr);
    long ReadLong(long addr);
    void Write(long addr, byte[] b);
    void WriteCode(long addr, byte[] b);
    void Protect(long addr, int size, uint prot);
    void Suspend();
    void Resume();
}
