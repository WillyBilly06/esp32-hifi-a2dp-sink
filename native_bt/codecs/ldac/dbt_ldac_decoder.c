#include "dbt_ldac.h"
#include "ldac_dec.h"

typedef struct {
    const uint8_t *batch;                    /* packet that is being decoded */
    dbt_ldac_frame_t batch_frames[DBT_LDAC_MAX_FRAMES];
    uint32_t batch_timestamp;
    uint8_t batch_count,batch_index;
} ldac_state_t;
/* One allocation: state, decoder */
static ldac_dec_t *decoder(ldac_state_t *s){return (ldac_dec_t *)((uint8_t *)s+((sizeof(*s)+7u)&~7u));}
static ldac_dec_mode_t mode(const dbt_codec_config_t *c){return c->cie[9]==4?LDAC_DEC_MONO:c->cie[9]==2?LDAC_DEC_DUAL:LDAC_DEC_STEREO;}

static void close_decoder(dbt_codec_decoder_t *d){
    if(d->state)dbt_codec_release(d,d->state);
    d->state=0;
}
static dbt_result_t reset_decoder(dbt_codec_decoder_t *d){
    ldac_state_t *s=d->state;if(!s)return DBT_INVALID;
    s->batch=0;s->batch_count=s->batch_index=0;
    ldac_dec_reset(decoder(s));return DBT_OK;
}
static dbt_result_t open_decoder(dbt_codec_decoder_t *d){
    dbt_codec_config_t checked;
    if(dbt_ldac_configure(d->config.cie,d->config.cie_size,&checked)!=DBT_OK || checked.rate!=d->config.rate ||
       checked.channels!=d->config.channels || checked.samples!=d->config.samples || checked.sample_bytes!=d->config.sample_bytes)return DBT_INVALID;
    uint32_t bytes=ldac_dec_bytes(checked.samples,mode(&checked));if(!bytes)return DBT_INVALID;
    ldac_state_t *s=(ldac_state_t *)dbt_codec_allocate(d,((sizeof(*s)+7u)&~7u)+bytes);if(!s)return DBT_NO_SPACE;
    d->state=s;ldac_dec_init(decoder(s),checked.samples,mode(&checked));
    return reset_decoder(d);
}
static dbt_result_t batch_finish(ldac_state_t *s,dbt_result_t result){
    s->batch=0;s->batch_count=s->batch_index=0;return result;
}
static dbt_result_t resume(dbt_codec_decoder_t *d,uint32_t now){
    (void)now;ldac_state_t *s=d->state;
    if(!s)return DBT_INVALID;
    if(!s->batch)return DBT_OK;
    while(s->batch_index<s->batch_count){
        unsigned i=s->batch_index;
        if(!ldac_dec_frame(decoder(s),s->batch+s->batch_frames[i].offset,s->batch_frames[i].size))return batch_finish(s,DBT_INVALID);
        dbt_result_t result=d->hooks.pcm(d->hooks.context,(uint8_t *)ldac_dec_pcm(decoder(s)),d->config.samples,&d->config,s->batch_timestamp+i*d->config.samples);
        if(result!=DBT_OK && result!=DBT_PENDING)return batch_finish(s,result);
        ++d->frames;++s->batch_index;
        if(result==DBT_PENDING)return result;
    }
    return batch_finish(s,DBT_OK);
}
static dbt_result_t media(dbt_codec_decoder_t *d,const dbt_avdtp_media_t *p,uint32_t now){
    ldac_state_t *s=d->state;
    if(!s || !p || !p->payload || p->payload_type<96)return DBT_INVALID;
    if(s->batch)return DBT_BUSY;
    uint8_t count=0;
    dbt_result_t result=dbt_ldac_packet_parse(&d->config,p->payload,p->size,s->batch_frames,DBT_LDAC_MAX_FRAMES,&count);
    if(result!=DBT_OK)return result;
    s->batch=p->payload;s->batch_timestamp=p->timestamp;s->batch_count=count;s->batch_index=0;
    return resume(d,now);
}
const dbt_codec_ops_t dbt_ldac_codec={"LDAC",dbt_ldac_configure,open_decoder,close_decoder,reset_decoder,media,0,resume,0};
