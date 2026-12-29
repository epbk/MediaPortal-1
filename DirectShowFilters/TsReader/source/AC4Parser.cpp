//The code is taken from ffmpeg.org

#include "AC4Parser.h"

const uint16_t AC4Parser::frame_len_base_48khz[] = {
   1920, 1920, 2048, 1536, 1536, 960, 960, 1024,
   768, 768, 512, 384, 384, 2048, 0, 0,
};

const uint8_t AC4Parser::frame_len_base_idx_48khz[] = {
1, 1, 0, 2, 2, 4, 4, 3, 5, 5, 6, 7, 7, 0, 0, 0,
};

const AC4Parser::AVRational AC4Parser::resampling_ratios[] = {
{25025, 24000},
{25, 24},
{15, 16},
{25025, 24000},
{25, 24},
{25025, 24000},
{25, 24},
{15, 16},
{25025, 24000},
{25, 24},
{15, 16},
{25025, 24000},
{25, 24},
{1, 1},
{1, 1},
{1, 1},
};

const uint8_t AC4Parser::channel_mode_nb_channels[] = {
1, 2, 3, 5, 6, 7, 8, 7, 8, 7, 8, 11, 12, 13, 14, 24, 0
};


AC4Parser::AC4Parser(CGolombBuffer* gb)
{
	m_gb = gb;
}


int AC4Parser::ac4_toc(AC4DecodeContext* s)
{
	int ret;

	s->version = m_gb->BitRead(2);
	if (s->version == 3)
		s->version += variable_bits(2);
	//av_log(s->avctx, AV_LOG_DEBUG, "bitstream version: %d\n", s->version);
	s->sequence_counter_prev = s->sequence_counter;
	s->sequence_counter = m_gb->BitRead(10);
	//av_log(s->avctx, AV_LOG_DEBUG, "sequence counter: %d\n", s->sequence_counter);

	s->wait_frames = m_gb->BitRead(1);
	if (s->wait_frames) {
		s->nb_wait_frames = m_gb->BitRead(3);
		if (s->nb_wait_frames > 0)
			m_gb->BitRead(2);
	}

	s->fs_index = m_gb->BitRead(1);
	s->frame_rate_index = m_gb->BitRead(4);
	//av_log(s->avctx, AV_LOG_DEBUG, "frame_rate_index: %d\n", s->frame_rate_index);
	s->frame_len_base = frame_len_base_48khz[s->frame_rate_index];
	s->num_ts_in_ats = get_num_ts_in_ats(s->frame_len_base);
	s->frame_len_base_idx = frame_len_base_idx_48khz[s->frame_rate_index];
	//av_log(s->avctx, AV_LOG_DEBUG, "frame_len_base: %d\n", s->frame_len_base);
	s->resampling_ratio = resampling_ratios[s->frame_rate_index];
	s->num_qmf_timeslots = s->frame_len_base / 64;
	s->num_aspx_timeslots = s->num_qmf_timeslots / s->num_ts_in_ats;
	s->ts_offset_hfgen = 3 * s->num_ts_in_ats;
	s->iframe_global = m_gb->BitRead(1);
	if (s->iframe_global) {
		s->have_iframe = 1;
	}
	else {
		ret = check_sequence(s);
		if (ret < 0)
			return ret;
	}
	if (m_gb->BitRead(1)) {
		s->nb_presentations = 1;
	}
	else {
		if (m_gb->BitRead(1)) {
			s->nb_presentations = 2 + variable_bits(2);
		}
		else {
			s->nb_presentations = 0;
		}
	}

	s->payload_base = 0;
	if (m_gb->BitRead(1)) {
		s->payload_base = m_gb->BitRead(5) + 1;
		if (s->payload_base == 0x20) {
			s->payload_base += variable_bits(3);
		}
	}

	//av_log(s->avctx, AV_LOG_DEBUG, "presentations: %d\n", s->nb_presentations);

	if (s->version <= 1) {
		for (int i = 0; i < s->nb_presentations; i++) {
			ret = ac4_presentation_info(s, &s->pinfo[i]);
			if (ret < 0)
				return ret;
		}
	}
	else {
		if (m_gb->BitRead(1)) {
			s->short_program_id = m_gb->BitRead(16);
			if (m_gb->BitRead(1)) {
				m_gb->BitRead(64); m_gb->BitRead(64); //skip_bits_long(gb, 16 * 8);
			}
		}

		for (int i = 0; i < s->nb_presentations; i++) {
			ret = ac4_presentation_v1_info(s, &s->pinfo[i]);
			if (ret < 0)
				return ret;
		}

		//av_log(s->avctx, AV_LOG_DEBUG, "total_groups: %d\n", s->total_groups + 1);
		for (int i = 0; i <= s->total_groups; i++) {
			ret = ac4_substream_group_info(s, &s->ssgroup[i]);
			if (ret < 0)
				return ret;
		}
	}

	substream_index_table(s);

	m_gb->BitByteAlign();//  align_get_bits(gb);

	//av_log(s->avctx, AV_LOG_DEBUG, "TOC size: %d\n", get_bits_count(gb) >> 3);

	return 0;
}

int AC4Parser::substream_index_table(AC4DecodeContext* s)
{
	int size_present;

	s->nb_substreams = m_gb->BitRead(2);
	if (s->nb_substreams == 0)
		s->nb_substreams = variable_bits(2) + 4;

	//av_log(s->avctx, AV_LOG_DEBUG, "nb_substreams: %d\n", s->nb_substreams);

	if (s->nb_substreams == 1) {
		size_present = m_gb->BitRead(1);
	}
	else {
		size_present = 1;
	}

	if (size_present) {
		for (int i = 0; i < s->nb_substreams; i++) {
			int more_bits = m_gb->BitRead(1);

			s->substream_size[i] = m_gb->BitRead(10);
			if (more_bits)
				s->substream_size[i] += variable_bits(2) << 10;
			//av_log(s->avctx, AV_LOG_DEBUG, "substream[%d] size: %d\n", i, s->substream_size[i]);
		}
	}

	return 0;
}

int AC4Parser::get_num_ts_in_ats(int frame_length)
{
	if (frame_length <= 2048 && frame_length >= 1536)
		return 2;

	return 1;
}

int AC4Parser::check_sequence(AC4DecodeContext* s)
{
	if (s->sequence_counter > 1020) {
		//av_log(s->avctx, AV_LOG_ERROR, "invalid sequence counter: %d\n", s->sequence_counter);
		return AVERROR_INVALIDDATA;
	}

	if (s->sequence_counter == s->sequence_counter_prev + 1)
		return 0;

	if (s->sequence_counter != 0 && s->sequence_counter_prev == 0)
		return 0;

	if (s->sequence_counter == 1 && s->sequence_counter_prev == 1020)
		return 0;

	if (s->sequence_counter == 0 && s->sequence_counter_prev == 0)
		return 0;

	//av_log(s->avctx, AV_LOG_ERROR, "unexpected sequence counter: %d vs %d\n", s->sequence_counter, s->sequence_counter_prev);
	return AVERROR_INVALIDDATA;
}


int AC4Parser::frame_rate_multiply_info(AC4DecodeContext* s, PresentationInfo* p)
{
	p->multiplier_bit = 0;

	switch (s->frame_rate_index) {
	case 2:
	case 3:
	case 4:
		p->multiplier = m_gb->BitRead(1);
		if (p->multiplier)
			p->multiplier_bit = m_gb->BitRead(1);
		p->frame_rate_factor = p->multiplier ? (p->multiplier_bit ? 4 : 2) : 1;
		break;
	case 0:
	case 1:
	case 7:
	case 8:
	case 9:
		p->multiplier = m_gb->BitRead(1);
		p->frame_rate_factor = p->multiplier ? 2 : 1;
		break;
	default:
		p->frame_rate_factor = 1;
		break;
	}

	return 0;
}

int AC4Parser::frame_rate_fractions_info(AC4DecodeContext* s, PresentationInfo* p)
{
	p->frame_rate_fraction = 1;
	if (s->frame_rate_index >= 5 && s->frame_rate_index <= 9) {
		if (p->frame_rate_factor == 1) {
			if (m_gb->BitRead(1))
				p->frame_rate_fraction = 2;
		}
	}

	if (s->frame_rate_index >= 10 && s->frame_rate_index <= 12) {
		if (m_gb->BitRead(1)) {
			if (m_gb->BitRead(1))
				p->frame_rate_fraction = 4;
			else
				p->frame_rate_fraction = 2;
		}
	}

	return 0;
}

int AC4Parser::presentation_config_ext_info(AC4DecodeContext* s)
{
	int n_skip_bytes;

	n_skip_bytes = m_gb->BitRead(5);
	if (m_gb->BitRead(1))
		n_skip_bytes += variable_bits(2) << 5;

	while (n_skip_bytes-- > 0)
		m_gb->BitRead(8);
	//skip_bits_long(gb, 8 * n_skip_bytes);

	return 0;
}

int AC4Parser::presentation_substream_info(AC4DecodeContext* s, PresentationSubstreamInfo* psi)
{
	psi->alternative = m_gb->BitRead(1);
	psi->pres_ndot = m_gb->BitRead(1);
	psi->substream_index = m_gb->BitRead(2);
	if (psi->substream_index == 3)
		psi->substream_index += variable_bits(2);
	s->substream_type[psi->substream_index] = ST_PRESENTATION;
	//av_log(s->avctx, AV_LOG_DEBUG, "presentation substream index: %d\n", psi->substream_index);

	return 0;
}


int AC4Parser::ac4_sgi_specifier(AC4DecodeContext* s, SubstreamGroupInfo* g)
{
	if (s->version == 1) {
		ASSERT(0); //av_assert0(0);
		//ac4_substream_group_info(s);
	}
	else {
		g->group_index = m_gb->BitRead(3);
		if (g->group_index == 7)
			g->group_index += variable_bits(2);
	}

	s->total_groups = FFMAX(s->total_groups, g->group_index);

	return 0;
}

int AC4Parser::ac4_presentation_v1_info(AC4DecodeContext* s, PresentationInfo* p)
{
	int single_substream_group;

	single_substream_group = m_gb->BitRead(1);
	if (single_substream_group != 1) {
		p->presentation_config = m_gb->BitRead(3);
		if (p->presentation_config == 7)
			p->presentation_config += variable_bits(2);
	}
	if (s->version != 1)
		p->presentation_version = get_unary(0, 31);

	if (single_substream_group != 1 && p->presentation_config == 6) {
		p->add_emdf_substreams = 1;
	}
	else {
		if (s->version != 1)
			p->mdcompat = m_gb->BitRead(3);

		if (m_gb->BitRead(1))
			p->presentation_id = variable_bits(2);

		frame_rate_multiply_info(s, p);
		frame_rate_fractions_info(s, p);
		emdf_info(s, &p->emdf[0]);

		if (m_gb->BitRead(1))
			p->enable_presentation = m_gb->BitRead(1);

		if (single_substream_group == 1) {
			ac4_sgi_specifier(s, &s->ssgroup[0]);
			p->n_substream_groups = 1;
		}
		else {
			p->multi_pid = m_gb->BitRead(1);
			switch (p->presentation_config) {
			case 0:
				/* Music and Effects + Dialogue */
				ac4_sgi_specifier(s, &s->ssgroup[0]);
				ac4_sgi_specifier(s, &s->ssgroup[1]);
				p->n_substream_groups = 2;
				break;
			case 1:
				/* Main + DE */
				ac4_sgi_specifier(s, &s->ssgroup[0]);
				ac4_sgi_specifier(s, &s->ssgroup[1]);
				p->n_substream_groups = 1;
				break;
			case 2:
				/* Main + Associated Audio */
				ac4_sgi_specifier(s, &s->ssgroup[0]);
				ac4_sgi_specifier(s, &s->ssgroup[1]);
				p->n_substream_groups = 2;
				break;
			case 3:
				/* Music and Effects + Dialogue + Associated Audio */
				ac4_sgi_specifier(s, &s->ssgroup[0]);
				ac4_sgi_specifier(s, &s->ssgroup[1]);
				ac4_sgi_specifier(s, &s->ssgroup[2]);
				p->n_substream_groups = 3;
				break;
			case 4:
				/* Main + DE + Associated Audio */
				ac4_sgi_specifier(s, &s->ssgroup[0]);
				ac4_sgi_specifier(s, &s->ssgroup[1]);
				ac4_sgi_specifier(s, &s->ssgroup[2]);
				p->n_substream_groups = 2;
				break;
			case 5:
				/* Arbitrary number of roles and substream groups */
				p->n_substream_groups = m_gb->BitRead(2) + 2;
				if (p->n_substream_groups == 5)
					p->n_substream_groups += variable_bits(2);

				for (int sg = 0; sg < p->n_substream_groups; sg++)
					ac4_sgi_specifier(s, &s->ssgroup[sg]);
				break;
			default:
				/* EMDF and other data */
				presentation_config_ext_info(s);
				break;
			}
		}
		p->pre_virtualized = m_gb->BitRead(1);
		p->add_emdf_substreams = m_gb->BitRead(1);
		presentation_substream_info(s, &p->psinfo);
	}

	if (p->add_emdf_substreams) {
		p->n_add_emdf_substreams = m_gb->BitRead(2);
		if (p->n_add_emdf_substreams == 0)
			p->n_add_emdf_substreams = variable_bits(2) + 4;
		for (int i = 0; i < p->n_add_emdf_substreams; i++)
			emdf_info(s, &p->emdf[i]);
	}

	return 0;
}

int AC4Parser::ac4_hsf_ext_substream_info(AC4DecodeContext* s, SubstreamInfo* ssi, int substream_present)
{
	if (substream_present) {
		ssi->hsf_ext_substream_index = m_gb->BitRead(2);
		if (ssi->hsf_ext_substream_index == 3)
			ssi->hsf_ext_substream_index += variable_bits(2);
	}

	return 0;
}

int AC4Parser::ac4_substream_info(AC4DecodeContext* s, PresentationInfo* p, SubstreamInfo* ssi)
{
	ssi->sus_ver = 0;
	ssi->channel_mode = channel_mode(false); //get_vlc2(gb, channel_mode_vlc.table, channel_mode_vlc.bits, 1);
	if (ssi->channel_mode < 0) {
		//av_log(s->avctx, AV_LOG_ERROR, "invalid channel mode: %d\n", ssi->channel_mode);
		return AVERROR_INVALIDDATA;
	}

	if (ssi->channel_mode == 16)
		ssi->channel_mode += variable_bits(2);

	if (s->fs_index == 1 && m_gb->BitRead(1))
		ssi->sf_multiplier = 1 + m_gb->BitRead(1);
	//av_log(s->avctx, AV_LOG_DEBUG, "sf_multiplier: %d\n", ssi->sf_multiplier);

	if (m_gb->BitRead(1))
		ssi->bitrate_indicator = bitrate_indicator(); //get_vlc2(gb, bitrate_indicator_vlc.table, bitrate_indicator_vlc.bits, 1);

	if (ssi->channel_mode == 7 ||
		ssi->channel_mode == 8 ||
		ssi->channel_mode == 9 ||
		ssi->channel_mode == 10) {
		ssi->add_ch_base = m_gb->BitRead(1);
	}

	if (m_gb->BitRead(1))
		content_type(s, p);

	for (int i = 0; i < p->frame_rate_factor; i++)
		ssi->iframe[i] = m_gb->BitRead(1);

	ssi->substream_index = m_gb->BitRead(2);
	if (ssi->substream_index == 3)
		ssi->substream_index += variable_bits(2);
	s->substream_type[ssi->substream_index] = ST_SUBSTREAM;
	//av_log(s->avctx, AV_LOG_DEBUG, "substream index: %d\n", ssi->substream_index);

	return 0;
}

int AC4Parser::ac4_substream_info_chan(AC4DecodeContext* s, SubstreamGroupInfo* g, int substreams_present, int sus_ver)
{
	SubstreamInfo* ssi = &g->ssinfo;

	ssi->sus_ver = sus_ver;
	ssi->channel_mode = channel_mode(true); //get_vlc2(gb, channel_mode_vlc.table, channel_mode_vlc.bits, 3);
	if (ssi->channel_mode < 0) {
		//av_log(s->avctx, AV_LOG_ERROR, "invalid chan channel mode: %d\n", ssi->channel_mode);
		return AVERROR_INVALIDDATA;
	}

	if (ssi->channel_mode == 16)
		ssi->channel_mode += variable_bits(2);

	if (ssi->channel_mode == 11 ||
		ssi->channel_mode == 12 ||
		ssi->channel_mode == 13 ||
		ssi->channel_mode == 14) {
		ssi->back_channels_present = m_gb->BitRead(1);
		ssi->centre_present = m_gb->BitRead(1);
		ssi->top_channels_present = m_gb->BitRead(2);
	}

	if (s->fs_index && m_gb->BitRead(1))
		ssi->sf_multiplier = 1 + m_gb->BitRead(1);
	//av_log(s->avctx, AV_LOG_DEBUG, "sf_multiplier: %d\n", ssi->sf_multiplier);

	if (m_gb->BitRead(1))
		ssi->bitrate_indicator = bitrate_indicator(); //get_vlc2(gb, bitrate_indicator_vlc.table, bitrate_indicator_vlc.bits, 1);

	if (ssi->channel_mode == 7 ||
		ssi->channel_mode == 8 ||
		ssi->channel_mode == 9 ||
		ssi->channel_mode == 10)
		ssi->add_ch_base = m_gb->BitRead(1);

	for (int i = 0; i < s->pinfo[0].frame_rate_factor; i++)
		ssi->iframe[i] = m_gb->BitRead(1);

	if (substreams_present) {
		ssi->substream_index = m_gb->BitRead(2);
		if (ssi->substream_index == 3)
			ssi->substream_index += variable_bits(2);
		//av_log(s->avctx, AV_LOG_DEBUG, "substream index: %d\n", ssi->substream_index);
	}

	return 0;
}

int AC4Parser::ac4_presentation_info(AC4DecodeContext* s, PresentationInfo* p)
{
	int ret;

	p->single_substream = m_gb->BitRead(1);
	if (p->single_substream != 1) {
		p->presentation_config = m_gb->BitRead(3);
		if (p->presentation_config == 0x7) {
			p->presentation_config += variable_bits(2);
		}
	}

	p->presentation_version = get_unary(0, 31);

	p->add_emdf_substreams = 0;
	if (p->single_substream != 1 && p->presentation_config == 6) {
		p->add_emdf_substreams = 1;
	}
	else {
		p->mdcompat = m_gb->BitRead(3);

		if (m_gb->BitRead(1))
			p->presentation_id = variable_bits(2);

		frame_rate_multiply_info(s, p);
		emdf_info(s, &p->emdf[0]);

		if (p->single_substream == 1) {
			ret = ac4_substream_info(s, p, &p->ssinfo);
			if (ret < 0)
				return ret;
		}
		else {
			p->hsf_ext = m_gb->BitRead(1);
			switch (p->presentation_config) {
			case 0:
				ret = ac4_substream_info(s, p, &p->ssinfo);
				if (ret < 0)
					return ret;
				ret = ac4_hsf_ext_substream_info(s, &p->ssinfo, 1);
				if (ret < 0)
					return ret;
				ret = ac4_substream_info(s, p, &p->ssinfo);
				if (ret < 0)
					return ret;
				break;
			default:
				presentation_config_ext_info(s);
			}
		}

		p->pre_virtualized = m_gb->BitRead(1);
		p->add_emdf_substreams = m_gb->BitRead(1);
	}

	if (p->add_emdf_substreams) {
		p->n_add_emdf_substreams = m_gb->BitRead(2);
		if (p->n_add_emdf_substreams == 0)
			p->n_add_emdf_substreams = variable_bits(2) + 4;

		for (int i = 0; i < p->n_add_emdf_substreams; i++)
			emdf_info(s, &p->emdf[i]);
	}

	return 0;
}

int AC4Parser::ac4_substream_group_info(AC4DecodeContext* s, SubstreamGroupInfo* g)
{
	int substreams_present;
	int n_lf_substreams;
	int hsf_ext;
	int sus_ver;
	int ret;

	substreams_present = m_gb->BitRead(1);
	hsf_ext = m_gb->BitRead(1);
	if (m_gb->BitRead(1)) {
		n_lf_substreams = 1;
	}
	else {
		n_lf_substreams = m_gb->BitRead(2) + 2;
		if (n_lf_substreams == 5)
			n_lf_substreams += variable_bits(2);
	}
	g->channel_coded = m_gb->BitRead(1);
	if (g->channel_coded) {
		for (int sus = 0; sus < n_lf_substreams; sus++) {
			if (s->version == 1) {
				sus_ver = m_gb->BitRead(1);
			}
			else {
				sus_ver = 1;
			}

			ret = ac4_substream_info_chan(s, g, substreams_present, sus_ver);
			if (ret < 0)
				return ret;
			if (hsf_ext)
				ac4_hsf_ext_substream_info(s, &g->ssinfo, substreams_present);
		}
	}
	else {
		if (m_gb->BitRead(1))
			oamd_substream_info(s, g, substreams_present);
		ASSERT(0); // av_assert0(0);
		/*for (int sus = 0; sus < n_lf_substreams; sus++) {
			  if (m_gb->BitRead(1)) {
				  ac4_substream_info_ajoc(substreams_present);
				  if (hsf_ext)
					  ac4_hsf_ext_substream_info(substreams_present);
			  } else {
				  ac4_substream_info_obj(substreams_present);
				  if (hsf_ext)
					  ac4_hsf_ext_substream_info(substreams_present);
			  }
		  }*/
	}

	if (m_gb->BitRead(1))
		content_type(s, NULL);

	return 0;
}


int AC4Parser::emdf_payloads_substream_info(AC4DecodeContext* s, EMDFInfo* e)
{
	e->substream_index = m_gb->BitRead(2);
	if (e->substream_index == 3)
		e->substream_index += variable_bits(2);

	return 0;
}

int AC4Parser::emdf_protection(AC4DecodeContext* s, EMDFInfo* e)
{
	int first, second;

	first = m_gb->BitRead(2);
	second = m_gb->BitRead(2);

	switch (first) {
	case 0:
		break;
	case 1:
		m_gb->BitRead(8); //skip_bits(gb, 8);
		break;
	case 2:
		m_gb->BitRead(32); //skip_bits_long(gb, 32);
		break;
	case 3:
		m_gb->BitRead(64); m_gb->BitRead(64); //skip_bits_long(gb, 128);
		break;
	}

	switch (second) {
	case 0:
		break;
	case 1:
		m_gb->BitRead(8); //skip_bits(gb, 8);
		break;
	case 2:
		m_gb->BitRead(32); //skip_bits_long(gb, 32);
		break;
	case 3:
		m_gb->BitRead(64); m_gb->BitRead(64); //skip_bits_long(gb, 128);
		break;
	}

	return 0;
}

int AC4Parser::emdf_info(AC4DecodeContext* s, EMDFInfo* e)
{
	e->version = m_gb->BitRead(2);
	if (e->version == 3)
		e->version += variable_bits(2);
	e->key_id = m_gb->BitRead(3);
	if (e->key_id == 7)
		e->key_id += variable_bits(3);

	if (m_gb->BitRead(1))
		emdf_payloads_substream_info(s, e);

	emdf_protection(s, e);

	return 0;
}


int AC4Parser::oamd_substream_info(AC4DecodeContext* s, SubstreamGroupInfo* ssi, int substreams_present)
{
	m_gb->BitRead(1); //skip_bits1(gb);
	if (substreams_present) {
		int substream_index = m_gb->BitRead(2);
		if (substream_index == 3)
			substream_index += variable_bits(2);
	}

	return 0;
}


int AC4Parser::content_type(AC4DecodeContext* s, PresentationInfo* p)
{
	m_gb->BitRead(3); //skip_bits(gb, 3);
	if (m_gb->BitRead(1)) {
		if (m_gb->BitRead(1)) {
			m_gb->BitRead(1); //skip_bits(gb, 1);
			m_gb->BitRead(16); //skip_bits(gb, 16);
		}
		else {
			int language_tag_bytes = m_gb->BitRead(6);

			while (language_tag_bytes-- > 0)
				m_gb->BitRead(8);
			//skip_bits_long(gb, 8 * language_tag_bytes);
		}
	}

	return 0;
}


int AC4Parser::variable_bits(int bits)
{
	int value = 0;
	int read_more;

	do
	{
		value += m_gb->BitRead(bits);
		read_more = m_gb->BitRead(1);
		if (read_more)
		{
			value <<= bits;
			value += 1 << bits;
		}
	} while (read_more);

	return value;
}

int AC4Parser::get_unary(int stop, int len)
{
	int i;

	for (i = 0; i < len && m_gb->BitRead(1) != stop; i++);
	return i;
}

int AC4Parser::channel_mode(bool bEx)
{
	// 0b0            = 0
	// 0b10
	// 0b1100         = 2
	// 0b1101
	// 0b1110
	// 0b1111000      = 5
	// 0b1111001
	// 0b1111010
	// 0b1111011
	// 0b1111100
	// 0b1111101      = 10
	// 0b1111110      = 11
	// 0b1111111      = 12
	// 
	// Ex
	// 0b11111100	  = 11
	// 0b11111101     = 12
	// 0b111111100    = 13
	// 0b111111101    = 14
	// 0b111111110    = 15
	// 0b111111111	  = 16

	int code;
	code = 0;

	if (m_gb->BitRead(1))
	{
		if (m_gb->BitRead(1))
		{
			code = 2 + m_gb->BitRead(2);

			if (code == 5)
			{
				code += m_gb->BitRead(3);

				if (bEx)
				{
					if (code == 11)
						code += m_gb->BitRead(1);
					else if (code == 12)
						code = 13 + m_gb->BitRead(2);
				}
				else if (code == 12)
					return 16;
			}
		}
		else
			code = 1;
	}

	return code;
}

int AC4Parser::bitrate_indicator()
{
	// 0b000   0
	// 0b010   1
	// 0b100   2
	// 0b110   3
	// 0b00100 4
	// 0b00101 5
	// 0b00110 6
	// 0b00111 7
	// 0b01100 8
	// 0b01101 9
	// 0b01110 10
	// 0b01111 11
	// 0b1X1XX(8 further values) Unlimited 12…19

	int code;
	code = m_gb->BitRead(2);

	if (m_gb->BitRead(1))
	{
		code = ((code + 1) << 2);
		code |= m_gb->BitRead(2);
	}

	return code;
}