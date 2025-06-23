// FIXME: license file, or use the -l option to generate the files with the header.

package vendor.amlogic.hardware.ccdataserver;

import vendor.amlogic.hardware.ccdataserver.ICCDataCallback;

@VintfStability
interface ICCDataServer {
    long connect();

    int disconnect(in long cId);

    int prepareForReading(in long cId, in int size, out android.hardware.common.fmq.MQDescriptor<byte,android.hardware.common.fmq.SynchronizedReadWrite> dataMQ);

    int prepareForWriting(in long cId, in int size, out android.hardware.common.fmq.MQDescriptor<byte,android.hardware.common.fmq.SynchronizedReadWrite> dataMQ);

    void setCallback(in long cId, in ICCDataCallback cb);
}
