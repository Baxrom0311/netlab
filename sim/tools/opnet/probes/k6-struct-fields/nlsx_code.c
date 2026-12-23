printf ("NLSX START success=%d failure=%d\n", (int) OPC_COMPCODE_SUCCESS, (int) OPC_COMPCODE_FAILURE);
mx = op_prg_mt_mutex_create (OPC_MT_MUTEX_READER_WRITER, 0, "NLSX Mutex");
printf ("NLSX M: mutex_create nil=%d one=%d\n", (int) (mx == OPC_NIL), (int) (mx == (PrgT_Mutex *) 0x1));
op_prg_mt_mutex_lock (mx, OPC_MT_MUTEX_LOCK_WRITER);
op_prg_mt_mutex_unlock (mx);
op_prg_mt_mutex_lock (mx, OPC_MT_MUTEX_LOCK_READER);
op_prg_mt_mutex_unlock (mx);
printf ("NLSX M: lock and unlock returned\n");
idx = op_pk_name_to_index ("wlan_mac", "Wlan Header");
pk = op_pk_create_fmt ("wlan_mac");
printf ("NLSX F: index=%d fresh total_size=%d is_set=%d type=%d struct=%d\n", idx, (int) op_pk_total_size_get (pk),
	(int) op_pk_fd_is_set (pk, idx), (int) op_pk_fd_type (pk, idx), (int) OPC_FIELD_TYPE_STRUCT);
h = nlsx_hdr (7);
rc = op_pk_fd_set_ptr (pk, idx, h, OPC_FIELD_SIZE_UNCHANGED, nlsx_copy, nlsx_free, sizeof (NlsxT_Hdr));
printf ("NLSX S1: fd_set_ptr unchanged rc=%d total_size=%d is_set=%d copies=%d frees=%d\n", (int) rc,
	(int) op_pk_total_size_get (pk), (int) op_pk_fd_is_set (pk, idx), nlsx_copies, nlsx_frees);
a = OPC_NIL;
rc = op_pk_fd_access_ptr (pk, idx, (void **) &a);
printf ("NLSX A1: access_ptr rc=%d same=%d seq=%d copies=%d\n", (int) rc, (int) (a == h), a ? a->seq : -1, nlsx_copies);
cp = op_pk_copy (pk);
printf ("NLSX C1: copy copies=%d frees=%d total_size=%d\n", nlsx_copies, nlsx_frees, (int) op_pk_total_size_get (cp));
c = OPC_NIL;
rc = op_pk_fd_access_ptr (cp, idx, (void **) &c);
printf ("NLSX C2: access_ptr on the copy rc=%d same_as_orig=%d seq=%d\n", (int) rc, (int) (c == h), c ? c->seq : -1);
if (c) c->retry = 1;
printf ("NLSX C3: write through the copy orig_retry=%d copy_retry=%d\n", h->retry, c ? c->retry : -1);
ro = OPC_NIL;
rc = op_pk_fd_access_read_only_ptr (cp, idx, (const void **) &ro);
printf ("NLSX R1: read_only_ptr rc=%d same_as_access=%d copies=%d\n", (int) rc, (int) (ro == c), nlsx_copies);
g = OPC_NIL;
rc = op_pk_fd_get_ptr (cp, idx, (void **) &g);
printf ("NLSX G1: get_ptr rc=%d same_as_access=%d retry=%d copies=%d frees=%d is_set=%d total_size=%d\n", (int) rc,
	(int) (g == c), g ? g->retry : -1, nlsx_copies, nlsx_frees, (int) op_pk_fd_is_set (cp, idx), (int) op_pk_total_size_get (cp));
op_pk_destroy (cp);
printf ("NLSX D1: destroy of the got-from copy frees=%d\n", nlsx_frees);
if (g) nlsx_free (g);
un = op_pk_create (0);
rc = op_pk_fd_set_ptr (un, 3, nlsx_hdr (9), 100, nlsx_copy, nlsx_free, sizeof (NlsxT_Hdr));
printf ("NLSX N1: numbered fd 3 size 100 rc=%d total_size=%d type=%d\n", (int) rc, (int) op_pk_total_size_get (un),
	(int) op_pk_fd_type (un, 3));
op_pk_destroy (un);
printf ("NLSX N2: destroy frees=%d\n", nlsx_frees);
pk2 = op_pk_create_fmt ("wlan_mac");
rc = op_pk_nfd_set_ptr (pk2, "Wlan Header", nlsx_hdr (11), nlsx_copy, nlsx_free, sizeof (NlsxT_Hdr));
a = OPC_NIL;
rc2 = op_pk_nfd_access_ptr (pk2, "Wlan Header", (void **) &a);
printf ("NLSX P1: nfd_set_ptr rc=%d nfd_access_ptr rc=%d seq=%d type=%d total_size=%d\n", (int) rc, (int) rc2,
	a ? a->seq : -1, (int) op_pk_nfd_type (pk2, "Wlan Header"), (int) op_pk_total_size_get (pk2));
g = OPC_NIL;
rc = op_pk_nfd_get_ptr (pk2, "Wlan Header", (void **) &g);
printf ("NLSX P2: nfd_get_ptr rc=%d same_as_access=%d is_set=%d copies=%d frees=%d\n", (int) rc, (int) (g == a),
	(int) op_pk_nfd_is_set (pk2, "Wlan Header"), nlsx_copies, nlsx_frees);
if (g) nlsx_free (g);
op_pk_destroy (pk2);
rc = op_pk_fd_set_ptr (pk, idx, nlsx_hdr (13), OPC_FIELD_SIZE_UNCHANGED, nlsx_copy, nlsx_free, sizeof (NlsxT_Hdr));
printf ("NLSX O1: set over a set field rc=%d frees=%d\n", (int) rc, nlsx_frees);
op_pk_destroy (pk);
printf ("NLSX X1: destroy of the original frees=%d copies=%d\n", nlsx_frees, nlsx_copies);
printf ("NLSX DONE\n");
