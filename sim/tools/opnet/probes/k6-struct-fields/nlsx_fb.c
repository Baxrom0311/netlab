typedef struct { int retry; int seq; } NlsxT_Hdr;
static int nlsx_copies = 0;
static int nlsx_frees = 0;

static void *
nlsx_copy (void * org, size_t size)
	{
	void *	p;
	nlsx_copies++;
	p = op_prg_mem_alloc (size);
	memcpy (p, org, size);
	return p;
	}

static void
nlsx_free (void * p)
	{
	nlsx_frees++;
	op_prg_mem_free (p);
	}

static NlsxT_Hdr *
nlsx_hdr (int seq)
	{
	NlsxT_Hdr *	h;
	h = (NlsxT_Hdr *) op_prg_mem_alloc (sizeof (NlsxT_Hdr));
	h->retry = 0;
	h->seq = seq;
	return h;
	}
