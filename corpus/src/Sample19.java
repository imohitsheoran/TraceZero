public class Sample19 {
    private final int value = 19;
    public int add(int x) { return value + x; }
    public static void main(String[] args) {
        System.out.println(new Sample19().add(1));
    }
}
