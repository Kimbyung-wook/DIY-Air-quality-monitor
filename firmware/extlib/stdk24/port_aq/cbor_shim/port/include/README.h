/* exp/st-sdk24: Arduino 2.0.17 include/cbor/port/include/cbor.h는 "../../tinycbor/src/cbor.h"를 찾지만 그 헤더가 빠져 있음.
 * 이 폴더를 -I로 주면 그 상대 경로가 ../tinycbor/src/cbor.h (SDK deps/cbor/tinycbor 0.5.4 헤더, MIT)로 풀림. 라이브러리 본체는 Arduino libcbor.a */
