//The code is taken from ffmpeg.org

#pragma once

#include "GolombBuffer.h"

class AC4Parser
{
#define MKTAG(a,b,c,d)   ((a) | ((b) << 8) | ((c) << 16) | ((unsigned)(d) << 24))
#define FFERRTAG(a, b, c, d) (-(int)MKTAG(a, b, c, d))
#define AVERROR_INVALIDDATA        FFERRTAG( 'I','N','D','A') ///< Invalid data found when processing input 


public:
    #define FFMAX(a,b) ((a) > (b) ? (a) : (b))
    #define FFMIN(a,b) ((a) > (b) ? (b) : (a))

    typedef struct AVRational
    {
        int num; ///< Numerator
        int den; ///< Denominator
    } AVRational;

    typedef struct EMDFInfo {
        int     version;
        int     key_id;
        int     substream_index;
    } EMDFInfo;

    enum SubstreamType {
        ST_SUBSTREAM,
        ST_PRESENTATION,
    };

    static const uint16_t frame_len_base_48khz[];
    static const uint8_t frame_len_base_idx_48khz[];
    static const AVRational resampling_ratios[];
    static const uint8_t channel_mode_nb_channels[];


    typedef struct PresentationSubstreamInfo {
        int     alternative;
        int     pres_ndot;
        int     substream_index;
    } PresentationSubstreamInfo;

    typedef struct Metadata {
        int     dialnorm_bits;
        int     pre_dmixtyp_2ch;
        int     phase90_info_2ch;
        int     loro_center_mixgain;
        int     loro_surround_mixgain;
        int     loro_dmx_loud_corr;
        int     ltrt_center_mixgain;
        int     ltrt_surround_mixgain;
        int     ltrt_dmx_loud_corr;
        int     lfe_mixgain;
        int     preferred_dmx_method;
        int     pre_dmixtyp_5ch;
        int     pre_upmixtyp_5ch;
        int     pre_upmixtyp_3_4;
        int     pre_upmixtyp_3_2_2;
        int     phase90_info_mc;
        int     surround_attenuation_known;
        int     lfe_attenuation_known;
        int     dc_block_on;

        int     loudness_version;
        int     loud_prac_type;
        int     dialgate_prac_type;
        int     loudcorr_type;
        int     loudrelgat;
        int     loudspchgat;
        int     loudstrm3s;
        int     max_loudstrm3s;
        int     truepk;
        int     max_truepk;
        int     prgmbndy;
        int     end_or_start;
        int     prgmbndy_offset;
        int     lra;
        int     lra_prac_type;
        int     loudmntry;
        int     max_loudmntry;

        int     drc_decoder_nr_modes;
        int     drc_eac3_profile;
    } Metadata;

    typedef struct SubstreamInfo {
        int     sus_ver;
        int     channel_mode;
        int     substream_index;
        int     hsf_ext_substream_index;
        int     sf_multiplier;
        int     bitrate_indicator;
        int     add_ch_base;
        int     iframe[4];
        int     back_channels_present;
        int     centre_present;
        int     top_channels_present;
        Metadata meta;
    } SubstreamInfo;

    typedef struct SubstreamGroupInfo {
        int           channel_coded;
        int           group_index;
        SubstreamInfo ssinfo;
    } SubstreamGroupInfo;

    typedef struct PresentationInfo {
        int     single_substream;
        int     enable_presentation;
        int     presentation_config;
        int     presentation_version;
        int     add_emdf_substreams;
        int     n_add_emdf_substreams;
        int     n_substream_groups;
        int     mdcompat;
        int     presentation_id;
        int     multiplier;
        int     multiplier_bit;
        int     pre_virtualized;
        int     frame_rate_factor;
        int     frame_rate_fraction;
        int     multi_pid;
        int     hsf_ext;
        EMDFInfo emdf[32];
        PresentationSubstreamInfo psinfo;
        SubstreamInfo ssinfo;
    } PresentationInfo;


    typedef struct AC4DecodeContext {
        int             target_presentation;

        int             version;
        int             sequence_counter;
        int             sequence_counter_prev;
        int             wait_frames;
        int             nb_wait_frames;
        int             fs_index;
        int             frame_rate_index;
        int             frame_len_base;
        int             frame_len_base_idx;
        AVRational      resampling_ratio;
        int             num_qmf_timeslots;
        int             num_aspx_timeslots;
        int             num_ts_in_ats;
        int             ts_offset_hfgen;
        int             transform_length;
        int             iframe_global;
        int             first_frame;
        int             have_iframe;
        int             nb_presentations;
        int             payload_base;
        int             short_program_id;
        int             nb_substreams;
        int             total_groups;
        int             substream_size[32];
        int             substream_type[32];

        PresentationInfo   pinfo[8];
        SubstreamGroupInfo ssgroup[8];
        //Substream          substream;
    } AC4DecodeContext;

    AC4Parser(CGolombBuffer* gb);

    int ac4_toc(AC4DecodeContext* s);

private:
    CGolombBuffer* m_gb;

    int variable_bits(int bits);
    int get_num_ts_in_ats(int frame_length);
    int check_sequence(AC4DecodeContext* s);
    int ac4_presentation_info(AC4DecodeContext* s, PresentationInfo* p);
    int emdf_info(AC4DecodeContext* s, EMDFInfo* e);
    int emdf_payloads_substream_info(AC4DecodeContext* s, EMDFInfo* e);
    int emdf_protection(AC4DecodeContext* s, EMDFInfo* e);
    int ac4_presentation_v1_info(AC4DecodeContext* s, PresentationInfo* p);
    int ac4_substream_group_info(AC4DecodeContext* s, SubstreamGroupInfo* g);
    int substream_index_table(AC4DecodeContext* s);
    int ac4_sgi_specifier(AC4DecodeContext* s, SubstreamGroupInfo* g);
    int frame_rate_multiply_info(AC4DecodeContext* s, PresentationInfo* p);
    int frame_rate_fractions_info(AC4DecodeContext* s, PresentationInfo* p);
    int presentation_config_ext_info(AC4DecodeContext* s);
    int presentation_substream_info(AC4DecodeContext* s, PresentationSubstreamInfo* psi);
    int oamd_substream_info(AC4DecodeContext* s, SubstreamGroupInfo* ssi, int substreams_present);
    int ac4_hsf_ext_substream_info(AC4DecodeContext* s, SubstreamInfo* ssi, int substream_present);
    int ac4_substream_info(AC4DecodeContext* s, PresentationInfo* p, SubstreamInfo* ssi);
    int ac4_substream_info_chan(AC4DecodeContext* s, SubstreamGroupInfo* g, int substreams_present, int sus_ver);
    int content_type(AC4DecodeContext* s, PresentationInfo* p);
    int get_unary(int stop, int len);
    int channel_mode(bool bEx);
    int bitrate_indicator();

};

