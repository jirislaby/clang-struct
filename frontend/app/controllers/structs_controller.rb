class StructsController < ApplicationController
  def index
    @title = 'Structures'
    order_dir = ''
    if params[:order_dir] == 'desc'
      order_dir = 'DESC';
    end

    case params[:order]
    when 'Struct/Union'
      order = 'struct.name ' + order_dir + ', src_file ' + order_dir
    else
      order = 'src_file ' + order_dir + ', struct.begLine ' + order_dir
    end
    # make the order total, so that the pages neither overlap nor skip rows
    order += ', struct.id ' + order_dir

    @structs = MyStruct
    if params[:nomacro] == '1'
      @structs = @structs.nomacro
    end
    if params[:nopacked] == '1'
      @structs = @structs.nopacked
    end
    unless params[:filter_struct].blank?
      @structs = @structs.where("struct.name LIKE ? ESCAPE '\\'", params[:filter_struct])
    end
    unless params[:filter_file].blank?
      @structs = @structs.where("source.src LIKE ? ESCAPE '\\'", params[:filter_file])
    end
    @structs = @structs.joins(:source)
    @structs_all_count = @structs.count # ALL COUNT

    @page = current_page
    @offset = @page * listing_limit
    @structs = @structs.offset(@offset).limit(listing_limit)
    @structs_count = (@structs_all_count - @offset).clamp(0, listing_limit)

    if @structs_all_count > @offset + listing_limit
      @next_page = @page + 1
    else
      @next_page = 0
    end
    @structs = @structs.select('struct.*', 'source.src AS src_file').order(order)

    respond_to do |format|
      format.html
    end
  end

  def show
    @struct = MyStruct.left_joins(:source).select('struct.*', 'source.src AS src_file').find(params[:id])
    @title = helpers.record_label(@struct.type, @struct.name, @struct.name_kind)

    # the records this one is nested in, outermost first
    @ancestors = []
    parent = @struct.parent
    while parent && @ancestors.length < 32
      ancestor = MyStruct.find_by(id: parent)
      break unless ancestor
      @ancestors.unshift(ancestor)
      parent = ancestor.parent
    end
    # Members of the struct and of all records nested in it (via parent),
    # ordered as in the source: a nested record's members go right after
    # the member at the record's location (sort_key is a path of positions).
    # The id keeps together the records starting at the same location (as
    # in struct_group()).
    # members at the same location (int a, b;) in the field order, if known
    member_order = Member.column_names.include?('idx') ? 'member.idx' : 'member.id'
    @members = Member.find_by_sql([<<~SQL, @struct.id])
      WITH RECURSIVE tree(id, level, path) AS (
        SELECT id, 0, '' FROM struct WHERE id = ?
        UNION ALL
        SELECT struct.id, tree.level + 1,
          tree.path || printf('%08d%05d.%010d/', struct.begLine, struct.begCol, struct.id)
        FROM tree JOIN struct ON struct.parent = tree.id
      )
      SELECT member.*, member.struct AS struct_id, tree.level,
        tree.path || printf('%08d%05d', member.begLine, member.begCol) AS sort_key
      FROM tree JOIN member ON member.struct = tree.id
      ORDER BY sort_key, tree.level, #{member_order};
    SQL

    respond_to do |format|
      format.html
    end
  end

end
