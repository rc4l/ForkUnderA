#ifndef MPG123_DECODER_H
#define MPG123_DECODER_H

#include "i_soundinternal.h"

#ifdef HAVE_MPG123

#ifdef _MSC_VER
#include <stddef.h>
typedef ptrdiff_t ssize_t;
#endif
#include "mpg123.h"

struct FMPG123Decoder : public FSoundDecoder
{
    virtual void getInfo(int *samplerate, ChannelConfig *chans, SampleType *type);

    virtual size_t read(char *buffer, size_t bytes);
    virtual bool seek(size_t ms_offset, bool ms, bool mayrestart) override;
    virtual size_t getSampleOffset();
    virtual size_t getSampleLength();

    FMPG123Decoder() : MPG123(0) { }
    virtual ~FMPG123Decoder();

protected:
    virtual bool open(FileReader *reader);

private:
    mpg123_handle *MPG123;
    bool Done;

    FileReader *Reader;
    static off_t file_lseek(void *handle, off_t offset, int whence);
    static ssize_t file_read(void *handle, void *buffer, size_t bytes);

    // Make non-copyable
    FMPG123Decoder(const FMPG123Decoder &rhs);
    FMPG123Decoder& operator=(const FMPG123Decoder &rhs);
};

#endif

#endif /* MPG123_DECODER_H */
