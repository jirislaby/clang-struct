class MembersController < ApplicationController
  def index
    @title = 'Members'
    order_dir = ''
    if params[:order_dir] == 'desc'
      order_dir = 'DESC';
    end

    case params[:order]
    when 'Member'
      order = 'member.name ' + order_dir + ', struct.name ' + order_dir
    when 'File'
      order = 'src_file ' + order_dir + ', member.begLine ' + order_dir
    when 'Uses'
      order = 'member.uses ' + order_dir + ', member.name ' + order_dir
    else
      order = 'struct.name ' + order_dir + ', member.begLine ' + order_dir
    end
    # make the order total, so that the pages neither overlap nor skip rows
    order += ', member.id ' + order_dir

    @members = Member
    if params[:unused] == '1'
      if params[:noimplicit] == '1'
        @members = @members.noimplicit
      else
        @members = @members.unused
      end
    end
    unless params[:filter_struct].blank?
      @members = @members.where("struct.name LIKE ? ESCAPE '\\'", params[:filter_struct])
    end
    unless params[:filter_member].blank?
      @members = @members.where("member.name LIKE ? ESCAPE '\\'", params[:filter_member])
    end
    if params[:noreserved] == '1'
      @members = @members.where('member.name NOT LIKE ? AND ' +
                                'member.name NOT LIKE ? AND ' +
                                'member.name NOT LIKE ? AND ' +
                                'member.name NOT LIKE ? AND ' +
                                'member.name NOT LIKE ? AND ' +
                                'member.name NOT LIKE ? AND ' +
                                'struct.name NOT LIKE ? AND ' +
                                'struct.name NOT LIKE ?',
                                '%dummy%', '%pad%', '%reserve%', '%resv%', '%rsvd%', '%unused%',
                                'compat_%', 'trace_event_raw_%')
    end
    unless params[:filter_file].blank?
      @members = @members.where("source.src LIKE ? ESCAPE '\\'", params[:filter_file])
    end
    if params[:nomacro] == '1'
      @members = @members.merge(MyStruct.nomacro)
    end
    if params[:nopacked] == '1'
      @members = @members.merge(MyStruct.nopacked)
    end

    listing_limit_cropped = listing_limit * 3 + 1

    @page = current_page
    @offset = @page * listing_limit

    # Count with left joins: SQLite drops those not needed by the filters.
    @members_all_count = @members.left_joins({:struct => :source}).
      offset(@offset).limit(listing_limit_cropped).count
    @members_count = [@members_all_count, listing_limit].min

    # Inner joins (the columns are NOT NULL) let SQLite walk the struct.name
    # index for the default order instead of sorting all the members. For
    # the other orders, scanning member and sorting is faster, so force that
    # (CROSS JOIN keeps the order of tables in SQLite).
    struct_join = order.start_with?('struct.name') ? 'INNER JOIN' : 'CROSS JOIN'
    @members = @members.joins("#{struct_join} struct ON struct.id = member.struct " +
                              'INNER JOIN source ON source.id = struct.src').
      offset(@offset).limit(listing_limit)

    @members_all_count += @offset
    if @members_all_count > @offset + listing_limit
      if @members_all_count >= @offset + listing_limit_cropped
        @members_all_count = "many"
      end
      @next_page = @page + 1
    else
      @next_page = 0
    end

    columns = ['member.*', 'member.struct AS struct_id',
               'struct.type AS struct_type',
               'struct.name AS struct_name',
               'struct.begLine AS struct_begLine',
               'source.src AS src_file']
    columns << 'struct.nameKind AS struct_name_kind' if MyStruct.column_names.include?('nameKind')
    @members = @members.select(*columns).order(order)

    respond_to do |format|
      format.html
    end
  end

end
