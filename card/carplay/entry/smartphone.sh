# CarPlay start step; read by /lsd/lsd.sh just before the menus start.
# With a row for the source list (smartphone.jar): if the menus did not come up last time with it, this start uses Audi's own menus.
SPT=/HBpersistence/smartphone-trying; SPL=/dev/shmem/smartphone-start.txt
echo "entry=none" > $SPL
if [ -s /lsd/smartphone.jar ]; then
  # this early the flash is still read-only; Audi's own start scripts make it writable the same way
  mount -uw /mnt/efs-persist
  if [ -f $SPT ]; then
    rm -f $SPT; echo "entry=left_out last_start_not_completed" > $SPL
  else
    echo 1 > $SPT
    if [ -s $SPT ]; then BOOTCLASSPATH="$BOOTCLASSPATH:/lsd/smartphone.jar"; echo "entry=loaded" > $SPL
    else echo "entry=left_out flash_read_only" > $SPL; fi
  fi
fi
if [ -s /lsd/smartphone-card.sh ]; then ksh /lsd/smartphone-card.sh < /dev/null > /dev/null 2>&1 & fi
